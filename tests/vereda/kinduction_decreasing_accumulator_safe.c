// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 4
// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Negative inputs take neither loop; an unconditional i-n bound is invalid.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 1000000)
    return 0;
  int k = n, i = 0;
  while (i < n) {
    --k;
    i += 2;
  }
  int j = 0;
  while (j < n / 2) {
    __VERIFIER_assert(k > 0);
    --k;
    ++j;
  }
}
