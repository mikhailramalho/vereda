// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first element is covered by the start value, not by the loop.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 100000
int main(void) {
  int a[N];
  for (int i = 0; i < N; i++)
    a[i] = __VERIFIER_nondet_int();
  int m = a[0];
  for (int i = 1; i < N; i++)
    if (a[i] > m)
      m = a[i];
  for (int i = 0; i < N; i++)
    if (a[i] > m)
      reach_error();
  return 0;
}
