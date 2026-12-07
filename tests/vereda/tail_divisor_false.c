// RUN: --unwind 10 -m32
// RUN: --unwind 10 -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Unwinding loop 0 iteration 1 .* function divide
// EXPECT: file \S*tail_divisor_false.c line 10 column \d+ function divide
// EXPECT-NOT: recursion unwinding assertion
// EXPECT: division by zero
unsigned divide(unsigned n, unsigned a) {
  if (!n) return a;
  unsigned q = 10 / (n - 3);
  return divide(n - 1, a + q);
}
int main(void) { return (int)divide(5, 0); }
