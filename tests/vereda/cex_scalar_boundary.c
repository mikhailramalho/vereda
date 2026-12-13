// RUN: -m32 --ub-signed-overflow-check --max-k-step 2
// RUN: -m64 --ub-signed-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: First overflow at iteration 0 \(zero-based\)
// EXPECT: ^  prod = -2147483648;
// EXPECT-NOT: ABSTRACT SUMMARY
int main(void) {
  int x = 1000, prod = -2147483647 - 1;
  while (x > 0) {
    prod += -1;
    --x;
  }
  return 0;
}
