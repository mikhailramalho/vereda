// The value tested is not the result of the trylock.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int lock = 1;
static int trylock(void) {
  if (__VERIFIER_nondet_int())
    return 0;
  if (lock != 1)
    reach_error();
  lock = 2;
  return 1;
}
static void unlock(void) {
  if (lock != 2)
    reach_error();
  lock = 1;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    int got = trylock();
    int other = __VERIFIER_nondet_int();
    if (other)
      unlock();
  }
  return 0;
}
