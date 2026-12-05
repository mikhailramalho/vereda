// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
volatile unsigned outer, inner;
int main(void) {
  unsigned body = 0;
  while (outer++ < 2) {
    inner = 0;
    while (inner++ < 2)
      ++body;
    __VERIFIER_assert(inner == 3);
  }
  __VERIFIER_assert(outer == 3);
  __VERIFIER_assert(body == 4);
}
