// RUN: --unwind 52 -m32
// RUN: --unwind 52 -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Unwinding loop 0 iteration 1 .* function sum
// EXPECT-NOT: recursion unwinding assertion
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
unsigned sum(unsigned n, unsigned a) { return n ? sum(n - 1, a + n) : a; }
int main(void) { __VERIFIER_assert(sum(50, 0) == 1275); return 0; }
