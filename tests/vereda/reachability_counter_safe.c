// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The range of the counter grows on every pass and stops at the constant it is
// compared with, however many passes that takes.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static unsigned count;
static void step(void) {
  count = 0;
  while (count < 100)
    count += __VERIFIER_nondet_int() & 1;
}
int main(void) {
  step();
  if (count > 100)
    reach_error();
}
