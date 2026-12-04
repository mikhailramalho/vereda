// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void *__memset_chk(void *, int, size_t, size_t);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 2 && cap <= 4);
  char a[4] = {0};
  __memset_chk(a, 9, 2, cap);
  assert(a[1] == 0);
}
