// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by bounded reduction
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 3)
    return 0;
  unsigned a[n];
  unsigned k = ~0u;
  for (int i = 0; i < n; ++i) {
    __VERIFIER_assume(a[i] == 1);
    k += a[i];
  }
  if (k == 0)
    reach_error();
}
