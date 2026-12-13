// RUN: -m32 --ub-signed-overflow-check --max-k-step 2
// RUN: -m64 --ub-signed-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ABSTRACT SUMMARY
// EXPECT-NOT: SCALAR REPLAY
int main(void) {
  int x = 1000, prod = 2147483640;
  while (x > 0) {
    prod += 3;
    --x;
  }
  int y = 500;
  while (y > 0) {
    prod += 2;
    --y;
  }
  return 0;
}
