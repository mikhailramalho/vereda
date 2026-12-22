// RUN: -m32 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
extern unsigned __VERIFIER_nondet_uint(void);
long cell = 1, other;
long *slot = &other;
__attribute__((noinline)) static void run(void) {
#if CASE == 0
  *slot = 0;
#else
  long *p = __VERIFIER_nondet_uint() ? &other : &cell;
  *p = 0;
#endif
  long x = 100;
  while (x > 0) x -= cell;
}
int main(void) {
#if CASE == 0
  if (__VERIFIER_nondet_uint()) slot = &cell;
#endif
  run();
  return 0;
}
