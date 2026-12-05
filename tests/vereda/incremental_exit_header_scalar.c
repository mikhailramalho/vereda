// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned counter = 0, body = 0;
  while (counter++ < 2)
    ++body;
  __VERIFIER_assert(counter == 3);
  __VERIFIER_assert(body == 2);
}
