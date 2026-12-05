// RUN: --unwind 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: unwinding assertion loop
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  while (counter++ < 1) {}
  __VERIFIER_assert(counter == 2);
}
