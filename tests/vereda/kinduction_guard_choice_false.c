// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned left, right;
static void run(unsigned *p) {
  for (unsigned i = 0; i < 100; ++i) {
    ++*p;
    if (right == 6) __VERIFIER_error();
  }
}
int main(void) {
  run(__VERIFIER_nondet_uint() ? &left : &right);
}
