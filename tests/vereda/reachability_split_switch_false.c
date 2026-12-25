// The default case sets the state of another mode.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int state = 1;
static int next(void) {
  switch (state) {
  case 1:
    state = 2;
    return 3;
  case 2:
    state = 3;
    return 5;
  default:
    state = 2;
    return 7;
  }
}
static void check(int mode) {
  if (state == 2 && mode != 3)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_int())
    check(next());
  return 0;
}
