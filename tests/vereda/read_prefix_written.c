// RUN: --property unreach-call --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The final check for 16 is false after the first loop. Trying it there must not
// refute what that loop writes, elements of at most 15.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001, max = 0;
  for (unsigned i = 0; i < n; ++i) {
    a[i] = __VERIFIER_nondet_uint() & 15;
    if (a[i] > 15)
      reach_error();
  }
  for (unsigned i = 0; i < n; ++i)
    a[i] += 16;
  for (unsigned i = 0; i < n; ++i)
    if (a[i] > max)
      max = a[i];
  unsigned x = __VERIFIER_nondet_uint();
  if (x < n && (a[x] < 16 || a[x] > max))
    reach_error();
}
