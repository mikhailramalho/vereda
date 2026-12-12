// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 4 --unlimited-k-steps=false
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 4 --unlimited-k-steps=false
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 1000000)
    return 0;
  int k = n == 1 ? (-2147483647 - 1) : n;
  for (int i = 0; i < n; i += 2)
    --k;
  for (int j = 0; j < n / 2; ++j) {
    if (k <= 0)
      return 0;
    --k;
  }
  return 0;
}
