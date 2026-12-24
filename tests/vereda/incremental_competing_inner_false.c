// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = 2$
// EXPECT-NOT: Replaying inputs
// EXPECT: ^FALSE_REACH$
// Both inner loops can stop the same enclosing cycle. The second
// still has a path to the final check when the first is cut.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned y = __VERIFIER_nondet_uint();
  unsigned n = 0;
  while (n++ < 8) {
    if (x == y) break;
    while (n++ < 8 && x > y) {
      x -= y;
    }
    while (n++ < 8 && x < y) {
      y -= x;
    }
  }
  if (x < y)
    reach_error();
}
