// The model must prove the copied bytes and suffix before the deliberate failure.
// RUN: --unwind 8 --multi-property
// RUN: --unwind 8 --multi-property -m32
// EXPECT: ^  SUCCESS +\[main\.assertion\.1\]
// EXPECT: ^  FAILED +\[main\.assertion\.2\]
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
extern void *__memset_chk(void *, int, size_t, size_t);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 2 && cap <= 4);
  char a[4] = {0};
  __memset_chk(a, 9, 2, cap);
  __VERIFIER_assert(a[0] == 9 && a[1] == 9 && a[2] == 0 && a[3] == 0);
  __VERIFIER_assert(a[1] == 0);
}
