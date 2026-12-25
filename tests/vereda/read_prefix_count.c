// RUN: --property unreach-call --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One loop counts the elements it writes and keeps their maximum. The claim
// about the maximum must leave the count of the same array valid.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001, max = 0;
  int count = 0, seen = 0;
  for (unsigned i = 0; i < n; ++i) {
    a[i] = __VERIFIER_nondet_uint();
    if (a[i] > 7) ++count;
    if (a[i] > max) max = a[i];
  }
  unsigned x = __VERIFIER_nondet_uint();
  if (x < n && a[x] > max) reach_error();
  for (unsigned i = 0; i < n; ++i)
    if (a[i] > 7) ++seen;
  if (seen != count) reach_error();
}
