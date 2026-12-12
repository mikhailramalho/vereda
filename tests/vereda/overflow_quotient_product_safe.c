// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate positive signed product in range
// EXPECT: Inductive step k = 1 holds
// EXPECT-NOT: Dropped loop invariant candidate positive signed product
// The first loop can exit early. Its step must also establish safety in the second loop.
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) {
  static int call;
  if (++call == 1) return 8;
  if (call == 2) return 3;
  return 0;
}
#endif

int main(void) {
  int len = __VERIFIER_nondet_int();
  if (len < 1 || (unsigned)len >= 2147483647u / 4u) len = 1;
  int factor = __VERIFIER_nondet_int();
  if (factor < 1 || (unsigned)factor >= 2147483647u / (4u * (unsigned)len))
    factor = 1;
  int i = 0;
  while (i < len && __VERIFIER_nondet_int()) ++i;
  for (int j = 0; j < len * factor; ++j)
    if (i % len == 1 && __VERIFIER_nondet_int()) break;
  return 0;
}
