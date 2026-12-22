// RUN: -m32 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 -DCASE=2 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=2 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
// No memory invariant may hide a callee, escaping address or partial store.
long cell = 1;
#if CASE == 0
__attribute__((noinline)) static void zero(void) { cell = 0; }
#elif CASE == 1
__attribute__((noinline)) static void zero(long *p) { *p = 0; }
#endif
__attribute__((noinline)) static void run(void) {
  long x = 100;
  while (x > 0) {
#if CASE == 0
    zero();
#elif CASE == 1
    zero(&cell);
#elif CASE == 2
    *(unsigned char *)&cell = 0;
#endif
    x -= cell;
  }
}
int main(void) {
  run();
  return 0;
}
