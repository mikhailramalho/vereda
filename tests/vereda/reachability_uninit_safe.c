// An uninitialised or unknown stored value is any value.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void check(void) {
  if (s != (short)s)
    reach_error();
}
int main(void) {
  while (1) {
    s = (short)__VERIFIER_nondet_int();
    if (s > 32767)
      check();
  }
}