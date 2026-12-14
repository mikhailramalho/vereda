// From #1774
// RUN: -m32 --property termination --max-k-step 5
// RUN: -m64 --property termination --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
// Three backedges expose a stuttering outer iteration.
int main(void) {
  unsigned x = 500;
  while (x > 1) {
    unsigned i = 0;
    while (i < 3) {
      if (__VERIFIER_nondet_int()) break;
      ++i;
    }
    x -= i == 3 ? 0 : 2;
  }
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
