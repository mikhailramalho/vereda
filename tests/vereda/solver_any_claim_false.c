// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// RUN: -m32 --property-file %S/properties/no-overflow.prp --unwind 6
// RUN: -m64 --property-file %S/properties/no-overflow.prp --unwind 6
// EXPECT: arithmetic overflow on mul
// EXPECT: ^VERIFICATION FAILED$
// The products overflow on the third round. A model of any claim is the
// verdict: proving that the subtractions asked before them cannot overflow
// on their own means relating 64-bit products, which does not end (#2662).
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int z = __VERIFIER_nondet_int(), k = __VERIFIER_nondet_int();
  long long x = 1, y = 1, c = 1, r = 0;
  for (int i = 0; i < 5; ++i) {
    r = 1 + x * z - x - z * y;
    if (c >= k)
      break;
    ++c;
    x = x * z + 1;
    y = y * z;
  }
  r = 1 + x * z - x - z * y;
  return r != 0;
}
