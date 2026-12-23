// RUN: -m32 --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
//
// The inaccessible final slot aliases the array checked at a fresh index.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int target, other[65];
int *table[66] = {[0 ... 64] = &target, [65] = &other[0]};

int main(void) {
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() % 65;
    *table[i] = 1;
    if (other[i])
      reach_error();
  }
}
