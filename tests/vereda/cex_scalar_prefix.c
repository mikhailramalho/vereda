// RUN: -m32 --ub-signed-overflow-check --max-k-step 2
// RUN: -m64 --ub-signed-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ABSTRACT SUMMARY
// EXPECT-NOT: SCALAR REPLAY
int main(void) {
  int x = 1000, prod = 2147483640;
  volatile int input = 3;
  int stride = input;
  while (x > 0) {
    prod += stride;
    --x;
  }
  return 0;
}
