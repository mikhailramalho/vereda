// An assumption narrows the scalar, and no further.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
static int s;
static void check(void) {
  if (s < 3)
    reach_error();
}
int main(void) {
  while (1) {
    s = __VERIFIER_nondet_int();
    __VERIFIER_assume(s > 3);
    check();
  }
}
