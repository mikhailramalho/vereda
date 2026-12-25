// RUN: -m32 --k-induction --max-k-step 5 --ub-pointer-check=false --property unreach-call
// RUN: -m64 --k-induction --max-k-step 5 --ub-pointer-check=false --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
//
// Both indices lie on the cycle through r, which selects the last slot in the
// third iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int target, other[2];
int *table[] = {[0 ... 2] = &target, [3] = other};

int main(void) {
  unsigned r = 0;
  for (;;) {
    unsigned t = r % 3;
    r = t + 1;
    *table[r] = 1;
    *table[t] = 1;
    if (other[__VERIFIER_nondet_uint() & 1])
      reach_error();
  }
}
