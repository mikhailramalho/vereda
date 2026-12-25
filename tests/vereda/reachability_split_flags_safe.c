// Callers with the lock held pass other flags than those without.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int lock = 1;
static void alloc(unsigned flags) {
  if (lock == 2 && (flags & 16))
    reach_error();
}
static void helper(unsigned flags) { alloc(flags | 32); }
int main(void) {
  while (__VERIFIER_nondet_int()) {
    helper(208);
    lock = 2;
    helper(0);
    lock = 1;
    alloc(208);
  }
  return 0;
}
