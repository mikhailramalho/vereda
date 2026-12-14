// Recovered inner recurrences compose through more than one LCSSA boundary.
// RUN: --unwind 2
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long long s = 17;
  for (unsigned i = 0; i < 1000000; ++i)
    for (unsigned j = 0; j < 1000000; ++j)
      for (unsigned k = 0; k < 1000000; ++k)
        ++s;
  __VERIFIER_assert(s == 17 + 1000000ULL * 1000000 * 1000000);
}
// Vereda: unmet EXPECT: Summarised 1 array loop\(s\)
// MODE: FUTURE
// Vereda: verdict FAILED
