// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A different load follows the guard.
long cell = 1;
int main(void) {
  for (unsigned i = 0; i < 3; ++i) {
    if (cell <= 0) continue;
    cell = 0;
    long stride = cell;
    long x = 100;
    while (x > 0) x -= stride;
  }
  return 0;
}
