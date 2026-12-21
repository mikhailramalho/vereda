// RUN: --incremental-bmc --max-k-step 3 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: 5 symbols,.*peak memory
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
volatile unsigned first, second;
unsigned stamp;
__attribute__((noinline)) int first_test(void) {
  stamp = __VERIFIER_nondet_uint();
  return first++ < 1;
}
int main(void) {
  while (first_test()) {}
  // Reuse an existing input rather than adding a sixth symbol. The tail
  // assumption preserves the original three-body path after the cut.
  unsigned limit = stamp & 3u;
  while (second++ < limit)
    stamp = __VERIFIER_nondet_uint();
  __VERIFIER_assume(limit == 3);
  __VERIFIER_assert(first == 2);
  __VERIFIER_assert(second == 4);
}
