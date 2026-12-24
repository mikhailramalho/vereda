// A branch narrows the scalar only until the next write.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void check(void) {
  if (s == 0)
    reach_error();
}
int main(void) {
  while (1) {
    s = __VERIFIER_nondet_int();
    if (s != 0)
      check();
  }
}
