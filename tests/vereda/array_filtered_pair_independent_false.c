// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by bounded reduction
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void __VERIFIER_assume(int);

int main(void) {
  int a[2], b[2];
  for (int i = 0; i < 2; ++i) {
    int x = __VERIFIER_nondet_int();
    int y = __VERIFIER_nondet_int();
    __VERIFIER_assume(x > y);
    a[i] = x;
    b[i] = y;
  }
  if (a[1] < b[0])
    reach_error();
}
