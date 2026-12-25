// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Neither callee keeps the address, so the local's life need not be
// followed and the loop has a proof by induction.
extern int __VERIFIER_nondet_int(void);
#include <assert.h>
static void set(int *p) { *p = 1; }
static void outer(int *p) { set(p); }
int main(void) {
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < n; i++) {
    int l;
    outer(&l);
    assert(l == 1);
  }
  return 0;
}
