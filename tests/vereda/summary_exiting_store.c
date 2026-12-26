// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first store belongs to the summarized range, the last to the
// exiting visit. A single visit has no complete back edges.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned char a[10000];
  unsigned n = __VERIFIER_nondet_uint() ? 10000 : 1;
  unsigned i = 0;
  do {
    a[i] = i + 1;
  } while (++i < n);
  if (a[0] != 1 || a[n - 1] != (unsigned char)n)
    reach_error();
}
