// EXPECT: Checking bound k = 1$
// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
volatile unsigned counter;
__attribute__((noinline)) int test(void) { return counter++ < 4; }
int main(void) {
  unsigned body = 0;
  while (counter++ < 100 && test())
    ++body;
  __VERIFIER_assert(counter == 6);
  __VERIFIER_assert(body == 2);
}
