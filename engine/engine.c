/* BubblePop - engine.wasm   (SatisFactory Engine ABI v2)  -- FEATURE-COMPLETE
 *
 * Implements the full BubblePop_Spec.md voice + the in-engine reverb (Stages 1-5):
 *   Stage 1  attack-decay env (exp decay ~20ms..3s, softenable attack), master level,
 *            velocity->gain, 32-voice oldest-steal, peak meter (output channel 0).
 *   Stage 2  character (sine->inharmonic FM bell), brightness one-pole lowpass,
 *            pop_depth/pop_time downward pitch blip.
 *   Stage 3  vel_sense -> brightness (velocity opens the cutoff).
 *   Stage 4  optional pitched sample layer (sf_samples_loaded + binary map), sample_mix
 *            blend; inert when no samples are loaded.
 *   Stage 5  in-engine reverb: reverb_mix (dry/wet) + reverb_size (decay). Freeverb-style
 *            (8 combs + 4 allpasses); ALL buffers preallocated/sized in sf_init (no
 *            allocation in sf_process - D2 real-time rule).
 *
 * Envelope/timbre/sample params latch at note-on (percussive); level + reverb read per block.
 * Freestanding: -nostdlib, no libc. Own sine, own 2^x.
 */

#define EXPORT(n) __attribute__((export_name(n)))

#define NUM_PARAMS  12
#define PARAM_SLOTS 64
#define MAX_FRAMES  8192
#define MAX_VOICES  32
#define MAX_ZONES   64
#define TWO_PI      6.28318530717958647692f
#define INV_TWO_PI  0.15915494309189535f
#define INV_12      0.08333333333333333f

#define NCOMB     8
#define NAP       4
#define COMB_MAX  2048
#define AP_MAX    768

static float g_params[PARAM_SLOTS];
static float g_in [2 * MAX_FRAMES];
static float g_out[2 * MAX_FRAMES];
static float g_meter[1];

static int   g_sr        = 48000;
static int   g_maxFrames = 0;
static float g_inc[128];

typedef struct {
    unsigned pcmOffset, pcmFrames, sampleRate;
    unsigned char channels, rootNote, keyLow, keyHigh, velLow, velHigh, loopMode;
    unsigned loopStart, loopEnd, startTrim;
    float gain;
} Zone;
static Zone     g_zones[MAX_ZONES];
static int      g_numZones    = 0;
static unsigned g_pcmBase     = 0;
static int      g_haveSamples = 0;

typedef struct {
    int   active, stage;
    float phase, modPhase, inc, modRatio, modIndex;
    float env, atkStep, decCoef, amp;
    float lp, lpA;
    float blipSemis, blipCoef;
    int   smpActive;
    const float* smpPcm;
    float smpPos, smpStep, smpGain;
    unsigned smpFrames, smpCh, smpLoopMode, smpLoopStart, smpLoopEnd;
    unsigned age;
} Voice;
static Voice    g_voices[MAX_VOICES];
static unsigned g_clock = 0;

/* reverb (Freeverb-style); all buffers static = preallocated */
static const int  combTune[NCOMB] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
static const int  apTune[NAP]     = { 556, 441, 341, 225 };
static float g_combBuf[NCOMB][COMB_MAX];
static int   g_combLen[NCOMB];
static int   g_combIdx[NCOMB];
static float g_combStore[NCOMB];
static float g_apBuf[NAP][AP_MAX];
static int   g_apLen[NAP];
static int   g_apIdx[NAP];
static float g_combFb = 0.84f;
static const float g_damp = 0.2f, g_apFb = 0.5f, g_fixedGain = 0.015f;

enum { P_DECAY = 0, P_BRIGHTNESS, P_CHARACTER, P_POP_DEPTH, P_POP_TIME,
       P_ATTACK, P_SAMPLE_MIX, P_VEL_SENSE, P_REVERB_MIX, P_REVERB_SIZE, P_LEVEL, P_NATURAL_PITCH };

static int addr(const void* p) { return (int)(__UINTPTR_TYPE__)p; }

/* Freestanding memset: at -O2 the optimizer lowers the buffer-clearing loops in
 * sf_init() to a memset call. With -nostdlib there is no libc to provide it, so
 * define it here or the wasm link fails with "undefined symbol: memset". */
void* memset(void* dst, int c, __SIZE_TYPE__ n) {
    unsigned char* p = (unsigned char*) dst;
    while (n--) *p++ = (unsigned char) c;
    return dst;
}

static unsigned rdU16(const unsigned char* p) { return (unsigned) p[0] | ((unsigned) p[1] << 8); }
static unsigned rdU32(const unsigned char* p) {
    return (unsigned) p[0] | ((unsigned) p[1] << 8) | ((unsigned) p[2] << 16) | ((unsigned) p[3] << 24);
}
static float rdF32(const unsigned char* p) { union { unsigned u; float f; } b; b.u = rdU32(p); return b.f; }

static float osc_sin(float ph) {
    float x  = (ph - 0.5f) * TWO_PI;
    const float B = 1.27323954f, C = -0.405284735f;
    float ax = x < 0 ? -x : x;
    float y  = B * x + C * x * ax;
    float ay = y < 0 ? -y : y;
    y = 0.225f * (y * ay - y) + y;
    return -y;
}

static float exp2_approx(float x) {
    if (x <= -126.0f) return 0.0f;
    if (x >=  127.0f) return 3.0e38f;
    int n = (int) x; if ((float) n > x) --n;
    float f = x - (float) n;
    float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f
                 + f * (0.00961813f + f * 0.00133335f))));
    union { unsigned u; float fl; } b;
    b.u = (unsigned) ((n + 127) << 23);
    return p * b.fl;
}

static float reverb_tick(float in) {
    float x = in * g_fixedGain;
    float out = 0.0f;
    for (int c = 0; c < NCOMB; ++c) {
        int i = g_combIdx[c];
        float y = g_combBuf[c][i];
        g_combStore[c] = y * (1.0f - g_damp) + g_combStore[c] * g_damp;
        g_combBuf[c][i] = x + g_combStore[c] * g_combFb;
        if (++i >= g_combLen[c]) i = 0;
        g_combIdx[c] = i;
        out += y;
    }
    float s = out;
    for (int a = 0; a < NAP; ++a) {
        int i = g_apIdx[a];
        float bufout = g_apBuf[a][i];
        float y = -s + bufout;
        g_apBuf[a][i] = s + bufout * g_apFb;
        if (++i >= g_apLen[a]) i = 0;
        g_apIdx[a] = i;
        s = y;
    }
    return s;
}

EXPORT("sf_abi_version") int sf_abi_version(void) { return 2; }

EXPORT("sf_init") int sf_init(int sampleRate, int maxFrames) {
    if (maxFrames > MAX_FRAMES) return 1;
    g_sr        = sampleRate > 0 ? sampleRate : 48000;
    g_maxFrames = maxFrames;
    const float r = 1.0594630943592953f;
    float f = 440.0f; g_inc[69] = f / (float) g_sr;
    for (int n = 70; n < 128; ++n) { f *= r; g_inc[n] = f / (float) g_sr; }
    f = 440.0f;
    for (int n = 68; n >= 0; --n) { f /= r; g_inc[n] = f / (float) g_sr; }
    for (int v = 0; v < MAX_VOICES; ++v) { g_voices[v].active = 0; g_voices[v].smpActive = 0; }
    g_numZones = 0; g_haveSamples = 0;

    /* reverb: size each delay line for this rate + clear all state (preallocated) */
    for (int c = 0; c < NCOMB; ++c) {
        int len = combTune[c] * g_sr / 44100; if (len < 1) len = 1; if (len > COMB_MAX) len = COMB_MAX;
        g_combLen[c] = len; g_combIdx[c] = 0; g_combStore[c] = 0.0f;
        for (int k = 0; k < len; ++k) g_combBuf[c][k] = 0.0f;
    }
    for (int a = 0; a < NAP; ++a) {
        int len = apTune[a] * g_sr / 44100; if (len < 1) len = 1; if (len > AP_MAX) len = AP_MAX;
        g_apLen[a] = len; g_apIdx[a] = 0;
        for (int k = 0; k < len; ++k) g_apBuf[a][k] = 0.0f;
    }
    g_meter[0] = 0.0f;
    return 0;
}

EXPORT("sf_param_base")  int sf_param_base(void)  { return addr(g_params); }
EXPORT("sf_input_base")  int sf_input_base(void)  { return addr(g_in);  }
EXPORT("sf_output_base") int sf_output_base(void) { return addr(g_out); }
EXPORT("sf_output_channel_count") int sf_output_channel_count(void) { return 1; }
EXPORT("sf_meter_base")           int sf_meter_base(void)           { return addr(g_meter); }

EXPORT("sf_samples_loaded")
void sf_samples_loaded(int pcmBase, int pcmLen, int mapBase, int mapLen) {
    (void) pcmLen; (void) mapLen;
    g_numZones = 0; g_haveSamples = 0;
    const unsigned char* m = (const unsigned char*) (__UINTPTR_TYPE__) (unsigned) mapBase;
    if (rdU32(m) != 0x504D4653u) return;            /* 'SFMP' */
    int nz = (int) rdU16(m + 6);
    if (nz > MAX_ZONES) nz = MAX_ZONES;
    const unsigned char* base = m + 16;
    for (int i = 0; i < nz; ++i) {
        const unsigned char* r = base + (unsigned) i * 48u;
        Zone* Z = &g_zones[i];
        Z->pcmOffset = rdU32(r + 0); Z->pcmFrames = rdU32(r + 4); Z->sampleRate = rdU32(r + 8);
        Z->channels = r[12]; Z->rootNote = r[13]; Z->keyLow = r[14]; Z->keyHigh = r[15];
        Z->velLow = r[16]; Z->velHigh = r[17]; Z->loopMode = r[18];
        Z->loopStart = rdU32(r + 24); Z->loopEnd = rdU32(r + 28); Z->startTrim = rdU32(r + 32);
        Z->gain = rdF32(r + 36);
    }
    g_numZones = nz; g_pcmBase = (unsigned) pcmBase; g_haveSamples = (nz > 0);
}

EXPORT("sf_note_on")
void sf_note_on(int note, int velocity, int frameOffset) {
    (void) frameOffset;
    if (note < 0 || note > 127) return;

    int idx = -1;
    for (int v = 0; v < MAX_VOICES; ++v) if (!g_voices[v].active) { idx = v; break; }
    if (idx < 0) {
        unsigned oldest = 0xffffffffu; idx = 0;
        for (int v = 0; v < MAX_VOICES; ++v)
            if (g_voices[v].age < oldest) { oldest = g_voices[v].age; idx = v; }
    }

    const float decayN    = g_params[P_DECAY];
    const float brightN   = g_params[P_BRIGHTNESS];
    const float charN     = g_params[P_CHARACTER];
    const float depthN    = g_params[P_POP_DEPTH];
    const float popN      = g_params[P_POP_TIME];
    const float attackN   = g_params[P_ATTACK];
    const float velSenseN = g_params[P_VEL_SENSE];
    const float velNorm   = (float) (velocity < 1 ? 1 : velocity) * (1.0f / 127.0f);

    float decaySec = 0.02f * exp2_approx(decayN * 7.2288187f);
    float decSmp   = decaySec * (float) g_sr; if (decSmp < 1.0f) decSmp = 1.0f;
    float atkSmp   = (attackN * 0.1f) * (float) g_sr;
    float modRatio = 1.0f + charN * 2.5f;
    float modIndex = charN * 5.0f;
    float brightEff = brightN + (velSenseN * velNorm) * (1.0f - brightN);
    float cutoff = 60.0f * exp2_approx(brightEff * 8.6438562f);
    float w = TWO_PI * cutoff / (float) g_sr;
    float a = 1.0f - exp2_approx(-w * 1.442695f);
    if (a > 1.0f) a = 1.0f; if (a < 0.0f) a = 0.0f;
    float popSec = 0.005f + popN * 0.295f;
    float popSmp = popSec * (float) g_sr; if (popSmp < 1.0f) popSmp = 1.0f;

    Voice* x = &g_voices[idx];
    x->active   = 1;
    x->phase    = 0.0f;
    x->modPhase = 0.0f;
    x->inc      = g_inc[note];
    x->modRatio = modRatio;
    x->modIndex = modIndex;
    x->amp      = velNorm * (1.0f + 0.25f * velSenseN * velNorm);
    x->decCoef  = exp2_approx(-9.965784f / decSmp);
    x->lp       = 0.0f;
    x->lpA      = a;
    x->blipSemis = depthN * 12.0f;
    x->blipCoef  = exp2_approx(-6.643856f / popSmp);
    if (atkSmp >= 1.0f) { x->stage = 0; x->env = 0.0f; x->atkStep = 1.0f / atkSmp; }
    else                { x->stage = 1; x->env = 1.0f; x->atkStep = 0.0f; }

    x->smpActive = 0;
    if (g_haveSamples) {
        for (int zi = 0; zi < g_numZones; ++zi) {
            Zone* Z = &g_zones[zi];
            if (note >= (int) Z->keyLow && note <= (int) Z->keyHigh
                && velocity >= (int) Z->velLow && velocity <= (int) Z->velHigh) {
                x->smpActive    = 1;
                x->smpPcm       = (const float*) (__UINTPTR_TYPE__) (g_pcmBase + Z->pcmOffset);
                x->smpFrames    = Z->pcmFrames;
                x->smpCh        = Z->channels < 1 ? 1u : (unsigned) Z->channels;
                x->smpGain      = Z->gain;
                x->smpLoopMode  = Z->loopMode;
                x->smpLoopStart = Z->loopStart;
                x->smpLoopEnd   = Z->loopEnd;
                x->smpPos       = (float) Z->startTrim;
                /* natural_pitch (param 11): on -> ratio 1 (recorded pitch); off -> transpose to note */
                float pr = (g_params[P_NATURAL_PITCH] > 0.5f)
                               ? 1.0f
                               : exp2_approx((float) (note - (int) Z->rootNote) * INV_12);
                x->smpStep      = ((float) Z->sampleRate / (float) g_sr) * pr;
                break;
            }
        }
    }
    x->age = ++g_clock;
}

EXPORT("sf_note_off")
void sf_note_off(int note, int velocity, int frameOffset) { (void) note; (void) velocity; (void) frameOffset; }

EXPORT("sf_all_notes_off")
void sf_all_notes_off(void) { for (int v = 0; v < MAX_VOICES; ++v) { g_voices[v].active = 0; g_voices[v].smpActive = 0; } }

EXPORT("sf_process")
void sf_process(int numFrames) {
    if (numFrames < 0) return;
    if (numFrames > g_maxFrames) numFrames = g_maxFrames;

    float level  = g_params[P_LEVEL];
    float mix    = g_haveSamples ? g_params[P_SAMPLE_MIX] : 0.0f;
    if (mix < 0.0f) mix = 0.0f; if (mix > 1.0f) mix = 1.0f;
    float revMix = g_params[P_REVERB_MIX];  if (revMix < 0.0f) revMix = 0.0f; if (revMix > 1.0f) revMix = 1.0f;
    float revSz  = g_params[P_REVERB_SIZE]; if (revSz  < 0.0f) revSz  = 0.0f; if (revSz  > 1.0f) revSz  = 1.0f;
    g_combFb = 0.7f + revSz * 0.28f;        /* 0.70 .. 0.98 feedback (decay) */

    float* L = g_out;
    float* R = g_out + g_maxFrames;
    float  peak = 0.0f;

    for (int i = 0; i < numFrames; ++i) {
        float s = 0.0f;
        for (int v = 0; v < MAX_VOICES; ++v) {
            Voice* x = &g_voices[v];
            if (!x->active) continue;

            float mult = exp2_approx(x->blipSemis * INV_12);
            float cinc = x->inc * mult;
            float minc = cinc * x->modRatio;
            float mo = osc_sin(x->modPhase);
            float ph = x->phase + (x->modIndex * INV_TWO_PI) * mo;
            ph -= (float) (int) ph; if (ph < 0.0f) ph += 1.0f;
            float o = osc_sin(ph);
            x->lp += x->lpA * (o - x->lp);
            float synth = x->lp;

            float samp = 0.0f;
            if (x->smpActive) {
                unsigned i0 = (unsigned) x->smpPos;
                if (i0 < x->smpFrames) {
                    float frac = x->smpPos - (float) i0;
                    const float* p = x->smpPcm;
                    unsigned ch = x->smpCh;
                    float s0 = p[i0 * ch];
                    float s1 = (i0 + 1u < x->smpFrames) ? p[(i0 + 1u) * ch] : s0;
                    samp = (s0 + (s1 - s0) * frac) * x->smpGain;
                    x->smpPos += x->smpStep;
                    /* Forward loop wraps at loopEnd (not the end of the sample); one-shots
                       and invalid loop regions just play out and stop. Subtract the loop
                       length so the fractional read position is preserved across the wrap. */
                    if (x->smpLoopMode == 1u && x->smpLoopEnd > x->smpLoopStart) {
                        if (x->smpPos >= (float) x->smpLoopEnd)
                            x->smpPos -= (float) (x->smpLoopEnd - x->smpLoopStart);
                    } else if (x->smpPos >= (float) x->smpFrames) {
                        x->smpActive = 0;
                    }
                } else x->smpActive = 0;
            }

            /* Synth core always uses the AD envelope. A one-shot sample plays its full
               natural length un-enveloped; a *looped* sample has no end and no note-off
               to release it, so it rings out under the AD envelope instead (decay
               controls the tail) and lets the voice terminate below. */
            int   looping = (x->smpActive && x->smpLoopMode == 1u);
            float smpEnv  = looping ? x->env : 1.0f;
            float voice = ((1.0f - mix) * synth * x->env + mix * samp * smpEnv) * x->amp;
            s += voice;

            x->phase    += cinc; x->phase    -= (float) (int) x->phase;
            x->modPhase += minc; x->modPhase -= (float) (int) x->modPhase;
            x->blipSemis *= x->blipCoef;
            if (x->stage == 0) { x->env += x->atkStep; if (x->env >= 1.0f) { x->env = 1.0f; x->stage = 1; } }
            else               { x->env *= x->decCoef; if (x->env < 1.0e-4f) x->env = 0.0f; }
            /* A looped sample never ends on its own and never gets a note-off, so when
               the AD envelope has fully decayed, release it here so the voice can free
               (otherwise it would ring forever until voice-stolen). One-shots are left
               to finish naturally. The voice dies once the env is gone and no sample
               is still playing. */
            if (x->env <= 0.0f) {
                if (looping) x->smpActive = 0;
                if (!x->smpActive) x->active = 0;
            }
        }

        float wet = reverb_tick(s);
        float outS = ((1.0f - revMix) * s + revMix * wet) * level;
        L[i] = outS;
        R[i] = outS;
        float aa = outS < 0 ? -outS : outS;
        if (aa > peak) peak = aa;
    }
    g_meter[0] = peak;
}
