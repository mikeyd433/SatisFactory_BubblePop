/* Freestanding runtime shims for the -nostdlib wasm build.
 *
 * clang lowers aggregate zero/copy init (and some loops) to calls to memset /
 * memcpy / memmove / memcmp. A freestanding build (-nostdlib, no libc) has no
 * one to link them against, so we provide the four here. Behaviour is the exact
 * libc contract, so the engine initialises identically to any libc build.
 *
 * These are only referenced when the compiler chooses to emit the calls (newer
 * clang does; older clang inlines them). When unreferenced they are dead-stripped
 * by wasm-ld, so engine.wasm is unchanged where they aren't needed. engine.c is
 * never modified — this file is compiled alongside it.
 */

typedef unsigned long size_t;

void *memset(void *dst, int c, size_t n) {
  unsigned char *p = (unsigned char *)dst;
  unsigned char v = (unsigned char)c;
  for (size_t i = 0; i < n; i++) p[i] = v;
  return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  for (size_t i = 0; i < n; i++) d[i] = s[i];
  return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  if (d == s || n == 0) return dst;
  if (d < s) {
    for (size_t i = 0; i < n; i++) d[i] = s[i];
  } else {
    for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
  }
  return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *x = (const unsigned char *)a;
  const unsigned char *y = (const unsigned char *)b;
  for (size_t i = 0; i < n; i++) {
    if (x[i] != y[i]) return (int)x[i] - (int)y[i];
  }
  return 0;
}
