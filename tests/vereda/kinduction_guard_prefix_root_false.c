// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// q names values or other; a store through it is no affine store to values,
// so the prefix of values[i] does not cover everything the loop writes.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned values[100], other[100];
int main(void) {
  unsigned *q = __VERIFIER_nondet_uint() ? &values[99] : &other[99];
  for (unsigned i = 0; i < 100; ++i) {
    values[i] = 0;
    if (i == 0) *q = 1;
    if (i == 5 && values[99] != 0) __VERIFIER_error();
  }
}
