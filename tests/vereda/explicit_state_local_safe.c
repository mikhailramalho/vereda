// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL\b
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  int state = 0;
  for (;;) {
    int x = __VERIFIER_nondet_int();
    __VERIFIER_assume(x == 7 || x == 9);
    if (state != 0 && state != 4) __VERIFIER_error();
    if (x == 7) state = 4; else state = 0;
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL\b
// MODE: FUTURE
// Vereda: verdict UNKNOWN
