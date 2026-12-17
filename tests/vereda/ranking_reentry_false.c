// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: A linear ranking bounds every continuing iteration
int main(void) {
  int step = 1;
  for (int outer = 0; outer < 2; ++outer) {
    int x = 1;
    while (x > 0) x -= step;
    step = 0;
  }
  return 0;
}
