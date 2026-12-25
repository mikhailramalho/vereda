// The result that comes with the lock held is an error.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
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
    if (lock == 2 && got == 4)
      reach_error();
    lock = 1;
  }
  return 0;
}
