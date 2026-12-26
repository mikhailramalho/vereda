// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The comparison widens the element.
extern void reach_error(void);
extern signed char __VERIFIER_nondet_char(void);
#define N 100000
int main(void) {
  signed char a[N];
  for (int i = 0; i < N; i++)
    a[i] = __VERIFIER_nondet_char();
  signed char m = a[0];
  for (int i = 0; i < N; i++)
    if (a[i] > m)
      m = a[i];
  for (int i = 0; i < N; i++)
    if (a[i] > m)
      reach_error();
  return 0;
}
