// RUN: --ub-signed-overflow-check --unwind 5 -m32
// RUN: --ub-signed-overflow-check --unwind 5 -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Unwinding loop 0 iteration 1 .* function add
// EXPECT: file \S*tail_overflow_false.c line 9 column \d+ function add
// EXPECT-NOT: recursion unwinding assertion
int add(int n, int a) {
  if (!n) return a;
  return add(n - 1, a + 1);
}
int main(void) { return add(2, 2147483646); }
