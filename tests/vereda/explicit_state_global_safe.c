// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL\b
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int state;
int step(int x) {
  if (state == 0 && x == 7) state = 1;
  else if (state == 1 && x == 9) state = 2;
  else if (state == 2 && x == 7) state = 0;
  if (state == 3) __VERIFIER_error();
  return state;
}
int main(void) {
  for (;;) {
    int x = __VERIFIER_nondet_int();
    if (x != 7 && x != 9) return 0;
    step(x);
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL\b
// MODE: FUTURE
// Vereda: verdict UNKNOWN
