// RUN: --unwind 4 -DCASE=0
// RUN: --unwind 4 -DCASE=1
// RUN: --unwind 4 -DCASE=2
// RUN: --unwind 4 -DCASE=3
// RUN: --unwind 4 -DCASE=4
// RUN: --unwind 4 -DCASE=5
// RUN: --unwind 4 -DCASE=6
// RUN: --unwind 4 -DCASE=7
// RUN: --unwind 4 -DCASE=0 -m32
// RUN: --unwind 4 -DCASE=1 -m32
// RUN: --unwind 4 -DCASE=2 -m32
// RUN: --unwind 4 -DCASE=3 -m32
// RUN: --unwind 4 -DCASE=4 -m32
// RUN: --unwind 4 -DCASE=5 -m32
// RUN: --unwind 4 -DCASE=6 -m32
// RUN: --unwind 4 -DCASE=7 -m32
// RUN: --unwind 4 -DCASE=0 --property-file %S/properties/valid-memsafety.prp
// RUN: --unwind 4 -DCASE=0 -DDELTA=1
// RUN: --unwind 4 -DCASE=3 -DDELTA=1 -m32
// RUN: --unwind 4 -DCASE=1 -DSYMBOLIC
// RUN: --unwind 4 -DCASE=8
// RUN: --unwind 4 -DCASE=8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: (memcpy|memset) length exceeds object bounds
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
extern wchar_t *wcpncpy(wchar_t *, const wchar_t *, size_t);
extern wchar_t *__wmemcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmempcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmemmove_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcsncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcpncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
#ifndef DELTA
#define DELTA 0
#endif
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  wchar_t d[2] = {0}, s[2] = {0};
  // The requested element extent cannot fit an object. Its byte count wraps.
  volatile size_t count = SIZE_MAX / sizeof(wchar_t) + 1;
  size_t n = count + DELTA;
#ifdef SYMBOLIC
  n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= count && n <= count + 1);
#endif
#if CASE == 0
  wmemcpy(d, s, n);
#elif CASE == 1
  wmemmove(d, s, n);
#elif CASE == 2
  wcsncpy(d, s, n);
#elif CASE == 3
  wcpncpy(d, s, n);
#elif CASE == 4
  __wmemcpy_chk(d, s, n, SIZE_MAX);
#elif CASE == 5
  __wmemmove_chk(d, s, n, SIZE_MAX);
#elif CASE == 6
  __wcsncpy_chk(d, s, n, SIZE_MAX);
#elif CASE == 7
  __wcpncpy_chk(d, s, n, SIZE_MAX);
#else
  __wmempcpy_chk(d, s, n, SIZE_MAX);
#endif
  return 0;
}
