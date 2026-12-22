// RUN: -m32 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Checking bound k = 4
// EXPECT-NOT: Checking bound k = 1
// EXPECT: main.assertion.1
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned state = 0;
  for (;;) {
    unsigned input = __VERIFIER_nondet_uint();
    if (input != 1) return 0;
    if (state == 3) reach_error();
    if (state == 0) state = 1;
    else if (state == 1) state = 2;
    else state = 3;
  }
}
// Vereda: unmet EXPECT: Checking bound k = 4
// MODE: FUTURE
// Vereda: verdict FAILED
