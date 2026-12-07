// RUN: --unwind 10 -m32
// RUN: --unwind 10 -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Unwinding loop 0 iteration 1 .* function count
// EXPECT-NOT: Unwinding loop .* function fib
// EXPECT-NOT: unwinding assertion
extern void __VERIFIER_assert(int);
unsigned count(unsigned n) { return n ? count(n - 1) : 0; }
unsigned fib(unsigned n) {
  if (n < 2) return n;
  return fib(n - 1) + fib(n - 2);
}
int main(void) {
  __VERIFIER_assert(count(2) == 0);
  __VERIFIER_assert(fib(8) == 21);
  return 0;
}
