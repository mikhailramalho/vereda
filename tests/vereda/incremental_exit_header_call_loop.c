// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
volatile unsigned calls, work;
__attribute__((noinline)) int test(void) {
  volatile unsigned j = 0;
  while (j < 2) {
    ++work;
    ++j;
  }
  return calls++ < 2;
}
int main(void) {
  unsigned body = 0;
  while (test())
    ++body;
  __VERIFIER_assert(calls == 3);
  __VERIFIER_assert(work == 6);
  __VERIFIER_assert(body == 2);
}
