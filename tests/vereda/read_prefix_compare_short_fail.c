// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// The flag says nothing about the last element.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 8
int main(void) {
  int a[N], b[N], same = 1;
  for (int i = 0; i < N; i++) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 0; i < N - 1; i++)
    if (a[i] != b[i])
      same = 0;
  if (same)
    for (int i = 0; i < N; i++)
      if (a[i] != b[i])
        reach_error();
  return 0;
}
