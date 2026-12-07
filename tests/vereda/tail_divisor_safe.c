// RUN: --unwind 10 -m32
// RUN: --unwind 10 -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Unwinding loop 0 iteration 1 .* function divide
// EXPECT-NOT: recursion unwinding assertion
unsigned divide(unsigned n, unsigned a) {
  if (!n) return a;
  unsigned q = 10 / (n + 1);
  return divide(n - 1, a + q);
}
int main(void) { return (int)divide(5, 0); }
