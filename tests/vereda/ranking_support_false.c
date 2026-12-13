// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
int main(void) {
  long step = 1, x = 100;
  while (x > 0) {
    x -= step;
    step = step == 1 ? 0 : step;
  }
  return 0;
}
