// RUN: --incremental-bmc --max-k-step 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
volatile unsigned counter;
volatile unsigned tail;
int main(void) {
  unsigned body = 0;
  while (body < 10 && counter++ < 1 && ++tail < 4)
    ++body;
  __VERIFIER_assert(counter == 2);
  __VERIFIER_assert(tail == 1);
  __VERIFIER_assert(body == 1);
}
