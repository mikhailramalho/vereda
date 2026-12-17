// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5 -DALIAS
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
unsigned a[3];
int main(void) {
  while (__VERIFIER_nondet_int()) {
    ++a[0];
    ++a[2];
#ifdef ALIAS
    a[__VERIFIER_nondet_int() ? 1 : 2] = 0;
#else
    ((unsigned char *)&a[2])[0] ^= 1;
#endif
  }
  assert(a[0] == a[2]);
}
