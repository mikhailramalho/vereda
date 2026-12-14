// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long state = 0;
  for (;;) {
    unsigned long x = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(x == 4294967295UL || x == 9);
    if (state != 0 && state != 4294967295UL) __VERIFIER_error();
    if (x == 4294967295UL) state = 4294967295UL; else state = 0;
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
