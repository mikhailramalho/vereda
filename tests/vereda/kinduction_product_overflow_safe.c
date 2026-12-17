// RUN: --property-file %S/properties/no-overflow.prp --k-induction-parallel --max-k-step 3
// EXPECT: Inductive step product abstraction SAT; solving exact step
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);

int main(void) {
  while (__VERIFIER_nondet_int()) {
    int x = __VERIFIER_nondet_int();
    int y = __VERIFIER_nondet_int();
    if ((x | y) >= 0 && (x | y) < 32768) {
      volatile int z = x * y;
      (void)z;
    }
  }
}
