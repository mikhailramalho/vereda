// A test of the old value of a scalar must not narrow the new one.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int state;
static void check(void) {
  if (state == 3)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    int old = state;
    state = 3;
    if (old == 1)
      check();
    state = __VERIFIER_nondet_int();
  }
  return 0;
}
