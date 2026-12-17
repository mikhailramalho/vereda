// RUN: --property termination --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The second loop reuses main's entry signs, which allow z == 0.
extern long __VERIFIER_nondet_long(void);
int main(void) {
  long x = __VERIFIER_nondet_long(), y = __VERIFIER_nondet_long();
  long u = __VERIFIER_nondet_long(), z = __VERIFIER_nondet_long();
  if (y >= 1)
    while (x >= 0) x -= y;
  if (z >= 0)
    while (u >= 0) u -= z;
  return 0;
}
