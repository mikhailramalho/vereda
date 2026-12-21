// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
unsigned counter;
__attribute__((noinline)) int test(unsigned limit) {
  return counter++ < limit;
}
int main(void) {
  unsigned body = 0;
  while (test(2) && __VERIFIER_nondet_uint())
    ++body;
  __VERIFIER_assert(counter == body + 1);
  __VERIFIER_assert(body <= 2);
}
