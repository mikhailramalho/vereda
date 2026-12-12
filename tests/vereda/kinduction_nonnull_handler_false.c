// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --ub-uninit-check
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --ub-uninit-check
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: FAILED +\[main\.null-pointer-dereference\.1\].*null pointer passed as argument
// EXPECT: ^VERIFICATION FAILED$
// Clang checks the annotated argument on the failing branch. Counting its
// diagnostic handler as an external write would disable the step under
// initialization checking.
extern unsigned __VERIFIER_nondet_uint(void);

__attribute__((nonnull(1), noinline))
static void visit(int *p) { (void)p; }

int main(void) {
  int x = 0;
  for (unsigned i = 0; i < 100; i += __VERIFIER_nondet_uint() & 1)
    visit(i == 2 ? 0 : &x);
}
