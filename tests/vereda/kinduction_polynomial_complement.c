// RUN: -m32 --property unreach-call --k-induction --max-k-step 1 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1 --no-summarize-array-loops
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Consecutive values of x * ~x differ by -2 * (x + 1), including wrap.
extern void reach_error(void);
int main(void) {
  unsigned x = 0, y = 0;
  for (;;) {
    if (x * ~x != y)
      reach_error();
    ++x;
    y -= 2 * x;
  }
}
