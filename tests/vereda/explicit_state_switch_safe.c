// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
int state;
int main(void) {
  for (;;) {
    int x = __VERIFIER_nondet_int();
    switch (x) {
    case 7: state = 1; break;
    case 9:
      if (state != 0 && state != 1) __VERIFIER_error();
      state = 0;
      break;
    default: return 0;
    }
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
