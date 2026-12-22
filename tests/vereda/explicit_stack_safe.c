// From #1790
// RUN: -m32 --max-k-step 6 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --max-k-step 6 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static unsigned state;

__attribute__((noinline)) static unsigned step(unsigned n) {
  if (n) {
    unsigned child = step(n - 1);
    state = child;
    return child ^ 1;
  }
  for (unsigned i = 0; i < 2; ++i)
    state ^= i == 0 ? 1 : 3;
  while (__VERIFIER_nondet_uint() == 3)
    state ^= 1;
  return state;
}

int main(void) {
  while (__VERIFIER_nondet_uint() == 1) {
    unsigned saved = __VERIFIER_nondet_uint();
    state = 0;
    while (__VERIFIER_nondet_uint() == 2) {
      unsigned result = step(2);
      if (saved < 5 && result == 1)
        reach_error();
      state = 0;
    }
  }
  while (__VERIFIER_nondet_uint() == 4) {
    if (state != 0)
      reach_error();
  }
}

// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
