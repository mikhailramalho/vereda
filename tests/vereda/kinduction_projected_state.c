// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A fresh decision each time prevents a complete periodic summary.
// Only the register pair evolves on the shared iteration coordinate.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 0, y = 0, z = 0;
  for (;;) {
    if ((z & 128u) != 0 && y != x * ~x)
      reach_error();
    ++x;
    y -= 2 * x;
    z = __VERIFIER_nondet_uint();
  }
}
