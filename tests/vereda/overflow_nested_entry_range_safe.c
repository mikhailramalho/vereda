// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: No overflow check is left
// Keep both array walks live. The outer counter is bounded on entry to
// the inner loop, even when LVI loses that bound while solving its cycle.
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) { return 1; }
#endif
volatile int sink;
int main(void) {
  int a[100][100];
  for (int i=0; i<100; ++i) {
    for (int j=0; j<100; ++j) a[i][j]=__VERIFIER_nondet_int();
  }
  for (int i=0; i<100; ++i) {
    for (int j=0; j<100; ++j) sink=a[100-i-1][100-j-1];
  }
  return 0;
}
