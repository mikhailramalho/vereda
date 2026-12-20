// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: Checking bound k = 1$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
unsigned counter;
__attribute__((noinline)) int test(unsigned limit) {
  return counter++ < limit;
}
int main(void) {
  unsigned body = 0;
  while (test(2))
    ++body;
  __VERIFIER_assert(counter == 3);
  __VERIFIER_assert(body == 2);
}
