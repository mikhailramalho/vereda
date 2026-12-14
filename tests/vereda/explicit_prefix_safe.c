// From #1776
// RUN: -m32 --explicit-state-search --property unreach-call --max-k-step 3
// RUN: -m64 --explicit-state-search --property unreach-call --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

__attribute__((noinline)) static int test(int initial) {
  int state = initial;
  while (__VERIFIER_nondet_int() == 7) state ^= 1;
  return state;
}

__attribute__((noinline)) static int runTest(int mode) {
  int result = test(mode);
  return result ^ mode;
}

int main(void) {
  int unused = __VERIFIER_nondet_int();
  unused = 0;
  int feature = __VERIFIER_nondet_int();
  int enabled = __VERIFIER_nondet_int();
  int mode = feature < -3 ? 4 : 0;
  int result = runTest(mode);
  if (feature < -3 && enabled == 2 && result == 4) reach_error();
  return unused;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
