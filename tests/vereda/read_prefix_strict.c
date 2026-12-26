// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A strict claim: every element is below z where nothing was found.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 100000
int main(void) {
  int a[N];
  for (int i = 0; i < N; i++)
    a[i] = __VERIFIER_nondet_int();
  int found = 0, z = __VERIFIER_nondet_int();
  for (int i = 0; i < N; i++)
    if (a[i] >= z)
      found = 1;
  if (!found)
    for (int i = 0; i < N; i++)
      if (a[i] >= z)
        reach_error();
  return 0;
}
