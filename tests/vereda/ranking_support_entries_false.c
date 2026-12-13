// RUN: -m32 -DCASE=0 --property termination --max-k-step 2
// RUN: -m64 -DCASE=0 --property termination --max-k-step 2
// RUN: -m32 -DCASE=1 --property termination --max-k-step 2
// RUN: -m64 -DCASE=1 --property termination --max-k-step 2
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The step wraps to zero on re-entry, or a different load follows the guard.
long cell = 1;
int main(void) {
  unsigned char step = 128;
  for (unsigned i = 0; i < 3; ++i) {
#if CASE == 0
    long stride = step;
    step += 128;
#else
    if (cell <= 0) continue;
    cell = 0;
    long stride = cell;
#endif
    long x = 100;
    while (x > 0) x -= stride;
  }
  return 0;
}
