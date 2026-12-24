// An assumption narrows the scalar, and no further.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
extern void __VERIFIER_assume(int);
int main(void) {
  while (1) {
    s = __VERIFIER_nondet_int();
    __VERIFIER_assume(s > 3);
    if (s < 5)
      reach_error();
  }
}
