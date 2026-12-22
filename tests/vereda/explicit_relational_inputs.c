// RUN: -m32 --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Explicit-state search exhausted 2 reachable states
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned state = 0;
  for (;;) {
    unsigned x = __VERIFIER_nondet_uint();
    if (x < 3) return 0;
    if (x > 3) return 0;
    state ^= 1;
    if (state > 1) reach_error();
  }
}
// Vereda: unmet EXPECT: Explicit-state search exhausted 2 reachable states
// MODE: FUTURE
// Vereda: verdict UNKNOWN
