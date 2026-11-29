// With n near UINT_MAX, i += 2 wraps before reaching n, so no closed form
// holds: the loop must stay.
unsigned __VERIFIER_nondet_uint(void);
int main() {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned i;
  for (i = 0; i < n; i += 2)
    ;
  __VERIFIER_assert(i >= n);
}
// Imported from ESBMC regression/esbmc/array_loop_summary_stride_wrap
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
