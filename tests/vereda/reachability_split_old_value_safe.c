// A test of the old value of a scalar says nothing of the new one.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int state;
static void check(void) {
  if (state == 1)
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
