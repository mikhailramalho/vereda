// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Native UBSan stops at i == 7, before the eighth addition could overflow.
// No-overflow ignores unreachable as a violation, but it must still end the path.
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 8; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
volatile int sink;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 8) return 0;
  int s = 2147483640;
  for (int i = 0; i < n; i++) {
    if (i == 7)
      __builtin_unreachable();
    s = s + 1;
  }
  sink = s;
  return 0;
}
