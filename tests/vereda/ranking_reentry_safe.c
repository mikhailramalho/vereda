// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: A linear ranking bounds every continuing iteration
int main(void) {
  int step = 1;
  for (int outer = 0; outer < 2; ++outer) {
    int x = 1;
    while (x > 0) x -= step;
    step = 1;
  }
  return 0;
}
