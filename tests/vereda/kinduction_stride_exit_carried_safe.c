// From #1743
// RUN: -m32 --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// A copy at the next header needs its own preservation check.
extern unsigned long __VERIFIER_nondet_ulong(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n < 5 || n > 1000)
    return 0;
  unsigned long i = 2;
  while (i <= n)
    i += 3;
  for (unsigned long j = 0; j < n; ++j) {
    if (i <= n || i > n + 3)
      reach_error();
    if (i > n + 1)
      --i;
  }
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
