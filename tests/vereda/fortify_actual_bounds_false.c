// RUN: -m64 -DMODE=0
// RUN: -m32 -DMODE=0
// RUN: -m64 -DMODE=1
// RUN: -m32 -DMODE=1
// RUN: -m64 -DMODE=2
// RUN: -m32 -DMODE=2
// RUN: -m64 -DMODE=3
// RUN: -m32 -DMODE=3
// RUN: -m64 -DMODE=4
// RUN: -m32 -DMODE=4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: .*bounds
// A generous advertised bound must not hide the destination's actual size.
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void *__memset_chk(void *, int, size_t, size_t);
extern void *__memcpy_chk(void *, const void *, size_t, size_t);
extern void *__memmove_chk(void *, const void *, size_t, size_t);
extern void *__mempcpy_chk(void *, const void *, size_t, size_t);
extern char *__strcpy_chk(char *, const char *, size_t);
int main(void) {
  char dst[2] = {0}, src[4] = "abc";
  size_t n = __VERIFIER_nondet_ulong(), cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n == 3 && cap >= 4 && cap <= 8);
#if MODE == 0
  __memset_chk(dst, 7, n, cap);
#elif MODE == 1
  __memcpy_chk(dst, src, n, cap);
#elif MODE == 2
  __memmove_chk(dst, src, n, cap);
#elif MODE == 3
  __mempcpy_chk(dst, src, n, cap);
#else
  __strcpy_chk(dst, src, cap);
#endif
  return 0;
}
