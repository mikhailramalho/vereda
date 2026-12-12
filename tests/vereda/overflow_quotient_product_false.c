// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// The extra 16 admits a positive factor whose product with len exceeds INT_MAX.
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) {
  static int call;
  if (++call == 1) return 536870910;
  if (call == 2) return 16;
  return 0;
}
#endif

int main(void) {
  int len = __VERIFIER_nondet_int();
  if (len < 1 || (unsigned)len >= 2147483647u / 4u) len = 1;
  int factor = __VERIFIER_nondet_int();
  if (factor < 1 || (unsigned)factor >= 2147483647u / (4u * (unsigned)len) + 16u)
    factor = 1;
  int i = 0;
  while (i < len && __VERIFIER_nondet_int()) ++i;
  for (int j = 0; j < len * factor; ++j)
    if (i % len == 1 && __VERIFIER_nondet_int()) break;
  return 0;
}
