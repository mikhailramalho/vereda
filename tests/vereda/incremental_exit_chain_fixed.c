// RUN: --unwind 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: unwinding assertion
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  unsigned body = 0;
  while (counter++ < 10 && counter++ < 2)
    ++body;
  __VERIFIER_assert(counter == 4);
  __VERIFIER_assert(body == 1);
}
