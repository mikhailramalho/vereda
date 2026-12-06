// RUN: --incremental-bmc --max-k-step 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Checking bound k = 2
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  unsigned body = 0;
  while (counter++ < 1)
    ++body;
  __VERIFIER_assert(counter == 2);
  __VERIFIER_assert(body == 1);
}
