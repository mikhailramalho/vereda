// From #1775
// RUN: -m32 --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  unsigned state = 0;
  for (;;) {
    int x = __VERIFIER_nondet_int();
    __VERIFIER_assume(x <= 6 && (unsigned)x >= 2);
    if (x != 3) {
      if (state == 1 && (unsigned)x > 6 && x >= 0) reach_error();
      return 0;
    }
    state ^= 1;
  }
}

// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
