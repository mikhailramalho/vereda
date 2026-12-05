// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Violated property:
extern void __VERIFIER_assert(int);
unsigned counter;
__attribute__((noinline)) int test(void) {
  __VERIFIER_assert(counter < 2);
  return counter++ < 2;
}
int main(void) {
  while (test()) {}
}
