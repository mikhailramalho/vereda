// RUN: --incremental-bmc --max-k-step 3 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: 5 symbols,.*peak memory
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
volatile unsigned first, second;
unsigned stamp;
__attribute__((noinline)) int first_test(void) {
  stamp = __VERIFIER_nondet_uint();
  return first++ < 1;
}
int main(void) {
  while (first_test()) {}
  while (second++ < 3)
    stamp = __VERIFIER_nondet_uint();
  __VERIFIER_assert(first == 2);
  __VERIFIER_assert(second == 4);
}
