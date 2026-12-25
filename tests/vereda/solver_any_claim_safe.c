// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// RUN: -m32 --property-file %S/properties/no-overflow.prp --unwind 6
// RUN: -m64 --property-file %S/properties/no-overflow.prp --unwind 6
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of solver_any_claim_false: a small ratio keeps every
// product in range, and all claims are proved.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int z = __VERIFIER_nondet_int(), k = __VERIFIER_nondet_int();
  if (z < -8 || z > 8)
    return 0;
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
