// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: KNOWNBUG
// Two claims compare one array with two others. The step makes each claim true
// by replacing an element, and the later one undoes the earlier one.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 100000
int main(void) {
  int a[N], b[N], c[N], same = 1;
  for (int i = 0; i < N; i++) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 0; i < N; i++) {
    if (a[i] != b[i])
      same = 0;
    c[i] = a[i];
  }
  if (same)
    for (int i = 0; i < N; i++)
      if (a[i] != b[i])
        reach_error();
  for (int i = 0; i < N; i++)
    if (a[i] != c[i])
      reach_error();
  return 0;
}
