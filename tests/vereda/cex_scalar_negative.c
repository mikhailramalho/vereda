// RUN: -m32 --ub-signed-overflow-check --max-k-step 2
// RUN: -m64 --ub-signed-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: First overflow at iteration 2 \(zero-based\)
// EXPECT: ^  prod = -2147483646;
// EXPECT: ^  x = 1999999998;
// EXPECT-NOT: ABSTRACT SUMMARY
int main(void) {
  int x = 2000000000, prod = -2147483640;
  while (x >= 0) {
    prod += -3;
    --x;
  }
  return 0;
}
