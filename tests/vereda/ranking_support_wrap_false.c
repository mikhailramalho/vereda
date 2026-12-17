// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The step wraps to zero on re-entry.
int main(void) {
  unsigned char step = 128;
  for (unsigned i = 0; i < 3; ++i) {
    long stride = step;
    step += 128;
    long x = 100;
    while (x > 0) x -= stride;
  }
  return 0;
}
