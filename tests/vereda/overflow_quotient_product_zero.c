// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Loop invariant candidate positive signed product
// At len = 1 << 30 the unsigned scale wraps to zero before the division.
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) {
  static int call;
  if (++call == 1) return 1073741824;
  if (call == 2) return 16;
  return 0;
}
#endif

int main(void) {
  int len = __VERIFIER_nondet_int();
  if (len < 1) len = 1;
  int factor = __VERIFIER_nondet_int();
  if (factor < 1 || (unsigned)factor >= 2147483647u / (4u * (unsigned)len))
    factor = 1;
  int i = 0;
  while (i < len && __VERIFIER_nondet_int()) ++i;
  for (int j = 0; j < len * factor; ++j)
    if (i % len == 1 && __VERIFIER_nondet_int()) break;
  return 0;
}
