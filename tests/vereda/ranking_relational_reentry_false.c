// RUN: -m32 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 -DCASE=2 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=2 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#define FLOOR 0
#define RESET 0
#define TOGGLE 2
// CASE 0: decrement bounded below; CASE 1: modular doubling and reset;
// CASE 2: xor alternates two positive steps. Updates cross outer re-entry.
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
#if CASE == 0
  unsigned floor = (__VERIFIER_nondet_uchar() & 1u) + FLOOR;
  unsigned step = floor + 1;
#elif CASE == 1
  unsigned step = 1u << 31;
#else
  unsigned step = 2;
#endif
  for (unsigned outer = 0; outer < 6; ++outer) {
    unsigned x = 1;
    while (x > 0) x = x > step ? x - step : 0;
#if CASE == 0
    step = step > floor ? step - 1 : step;
#elif CASE == 1
    step *= 2;
    step = step == 0 ? RESET : step;
#else
    step ^= TOGGLE;
#endif
  }
  return 0;
}
