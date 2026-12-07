// RUN: --unwind 12 -m32
// RUN: --unwind 12 -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Unwinding loop 0 iteration 1 .* function product
// EXPECT-NOT: recursion unwinding assertion
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
unsigned product(unsigned n) { return n ? n * product(n - 1) : 1; }
int main(void) { __VERIFIER_assert(product(10) == 3628800); return 0; }
