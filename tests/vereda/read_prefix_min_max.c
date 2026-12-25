// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two claims about one element, read later at an arbitrary index.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 100000
int main(void) {
  int a[N];
  for (int i = 0; i < N; i++)
    a[i] = __VERIFIER_nondet_int();
  int m = a[0], l = a[0], k = __VERIFIER_nondet_int();
  for (int i = 0; i < N; i++) {
    if (a[i] > m)
      m = a[i];
    if (a[i] < l)
      l = a[i];
  }
  if (k >= 0 && k < N && (a[k] > m || a[k] < l))
    reach_error();
  return 0;
}
