// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Proved by bounded reduction
// A rejected choice may leave an arbitrary cell in the proof image.
// Recover the original assumptions before reporting a counterexample.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  int key = __VERIFIER_nondet_int();
  int a[2];
  for (int i = 0; i < 2; ++i) {
    int x = __VERIFIER_nondet_int();
    a[i] = x;
    __VERIFIER_assume(x == key);
  }
  if (a[1] != key)
    reach_error();
}
