// Each state of the lock has its own result.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int lock = 1;
static int grab(void) {
  if (__VERIFIER_nondet_int())
    return 3;
  lock = 2;
  return 4;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    int got = grab();
    if (lock == 2 && got == 3)
      reach_error();
    lock = 1;
  }
  return 0;
}
