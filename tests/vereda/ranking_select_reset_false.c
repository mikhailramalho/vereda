// RUN: -m32 -DCASE=0 --property termination --max-k-step 4
// RUN: -m64 -DCASE=0 --property termination --max-k-step 4
// RUN: -m32 -DCASE=1 --property termination --max-k-step 4
// RUN: -m64 -DCASE=1 --property termination --max-k-step 4
// RUN: -m32 -DCASE=2 --property termination --max-k-step 4
// RUN: -m64 -DCASE=2 --property termination --max-k-step 4
// RUN: -m32 -DCASE=3 --property termination --max-k-step 4
// RUN: -m64 -DCASE=3 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A later entry resets zero through a select; the twin retains zero.
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
  long step = 100;
  for (unsigned outer = 0; outer < 6; ++outer) {
#if CASE == 0
    step = step == 0 ? 0 : step;
#elif CASE == 1
    step = step > 0 ? step : 0;
#elif CASE == 2
    step = 0 < step ? step : 0;
#else
    step = step != 0 ? step : 0;
#endif
    long x = 100;
    while (x > 0) x -= step;
    step = __VERIFIER_nondet_uchar();
  }
  return 0;
}
