// From #1743
// RUN: -m32 --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Negative limits skip the first loop. Delay the check past the first base case.
extern long __VERIFIER_nondet_long(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  long n = __VERIFIER_nondet_long();
  if (n > 1000)
    return 0;
  long i = 0;
  while (i < n)
    i += 2;
  for (long j = 0; j < 100; ++j) {
    if (j == 3 && n >= 0 && i > n + 1)
      reach_error();
  }
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
