// RUN: -m32 --k-induction --max-k-step 2 --ub-pointer-check=false --property unreach-call
// RUN: -m64 --k-induction --max-k-step 2 --ub-pointer-check=false --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
//
// The last reachable slot aliases the array checked at a fresh index.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int target, other[65];
int *table[65] = {[0 ... 63] = &target, [64] = &other[0]};

int main(void) {
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() % 65;
    *table[i] = 1;
    if (other[i])
      reach_error();
  }
}
