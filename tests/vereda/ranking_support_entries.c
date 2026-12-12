// RUN: -m32 -DCASE=0 --property termination --max-k-step 2
// RUN: -m64 -DCASE=0 --property termination --max-k-step 2
// RUN: -m32 -DCASE=1 --property termination --max-k-step 2
// RUN: -m64 -DCASE=1 --property termination --max-k-step 2
// RUN: -m32 -DCASE=2 --property termination --max-k-step 2
// RUN: -m64 -DCASE=2 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
long cell = 1;
int main(void) {
  long step = 1;
  for (unsigned i = 0; i < 3; ++i) {
#if CASE == 2
    step = cell;
    if (step <= 0) continue;
    cell = 2;
#endif
#if CASE != 1
    long x = 100;
    while (x > 0) x -= step;
#endif
    step = step == 1 ? 2 : step;
  }
#if CASE == 1
  long x = 100;
  while (x > 0) x -= step;
#endif
  return 0;
}
