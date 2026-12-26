// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// An element changes after the loop has read it.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 8
int main(void) {
  int a[N];
  for (int i = 0; i < N; i++)
    a[i] = __VERIFIER_nondet_int();
  int m = a[0];
  for (int i = 0; i < N; i++)
    if (a[i] > m)
      m = a[i];
  a[3] = __VERIFIER_nondet_int();
  for (int i = 0; i < N; i++)
    if (a[i] > m)
      reach_error();
  return 0;
}
