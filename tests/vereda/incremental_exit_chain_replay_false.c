// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Resuming main
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
volatile unsigned counter;
__attribute__((noinline)) int test(void) { return counter++ < 4; }
int main(void) {
  unsigned body = 0;
  while (counter++ < 100 && test() && __VERIFIER_nondet_uint())
    ++body;
  __VERIFIER_assert(counter == 2 * body + 2);
  if (body == 2) __VERIFIER_assert(counter == 7);
}
