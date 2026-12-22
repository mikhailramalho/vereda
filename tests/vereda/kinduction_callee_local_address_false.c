// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// The callee leaves its local's address in an integer global. Native calls
// can reuse that address. The step must admit the repeated physical address
// while keeping the two objects' identities and lifetimes separate. The exact
// base must find this same-address execution instead of proving it safe.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned long addr;
int hit;
void remember(void) {
  int x = 1;
  if ((unsigned long)&x == addr)
    hit = x;
  addr = (unsigned long)&x;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    remember();
    if (hit)
      reach_error();
  }
}
