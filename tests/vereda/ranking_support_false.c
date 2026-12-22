// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
int main(void) {
  long step = 1, x = 100;
  while (x > 0) {
    x -= step;
    step = step == 1 ? 0 : step;
  }
  return 0;
}
