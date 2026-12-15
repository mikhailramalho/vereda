// RUN: -m32 -DCASE=0 --property termination --max-k-step 4
// RUN: -m64 -DCASE=0 --property termination --max-k-step 4
// RUN: -m32 -DCASE=1 --property termination --max-k-step 4
// RUN: -m64 -DCASE=1 --property termination --max-k-step 4
// RUN: -m32 -DCASE=2 --property termination --max-k-step 4
// RUN: -m64 -DCASE=2 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// Every reload must include all stores, including later loop iterations.
extern long __VERIFIER_nondet_long(void);
long cell = 1;
__attribute__((noinline)) static void run(void) {
  long local[1] = {1};
  long x = 100;
  while (x > 0) {
#if CASE == 0
    cell = cell == 1 ? 2 : cell;
    x -= cell;
#elif CASE == 1
    local[0] = local[0] == 1 ? 2 : local[0];
    x -= local[0];
#else
    long step = __VERIFIER_nondet_long();
    if (step <= 0) step = 2;
    cell = step;
    x -= cell;
#endif
  }
}
int main(void) {
  run();
  run();
  return 0;
}
