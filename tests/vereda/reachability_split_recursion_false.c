// A call that took the lock calls itself.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int lock = 1;
static void fail(void) { reach_error(); }
static void acquire(void) {
  if (lock != 1)
    fail();
  lock = 2;
}
static void release(void) {
  if (lock != 2)
    fail();
  lock = 1;
}
static void nest(int depth) {
  int took = __VERIFIER_nondet_int() != 0;
  if (took)
    acquire();
  if (depth && took)
    nest(depth - 1);
  if (took)
    release();
}
int main(void) {
  nest(__VERIFIER_nondet_int());
  return 0;
}
