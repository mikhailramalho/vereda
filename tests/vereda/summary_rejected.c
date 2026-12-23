// The first loop reads a previous iteration and the last has an
// assumption ending every path early. Only the independent writes in
// the middle loop admit a frame.
// RUN: --unwind 11
// EXPECT: Unwinding loop 0 iteration 1
// EXPECT-NOT: Unwinding loop 1 iteration
// EXPECT: Unwinding loop 2 iteration 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int a[10], b[10];
int main(void) {
  a[0] = 1;
  for (int i = 1; i < 10; i++)
    a[i] = a[i - 1] + 1;
  __VERIFIER_assert(a[9] == 10);
  for (int i = 0; i < 10; i++) {
    a[i] = 0;
    b[i] = 0;
  }
  __VERIFIER_assert(a[3] == 0 && b[3] == 0);
  for (int i = 0; i < 10; i++) {
    __VERIFIER_assume(i < 5);
    a[i] = 1;
  }
  __VERIFIER_assert(a[7] == 0);
  return 0;
}
