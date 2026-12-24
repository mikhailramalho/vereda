// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 56 --folded-term-budget 64
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 56 --folded-term-budget 64
// EXPECT: Replaying inputs at a competing loop cut
// EXPECT-NOT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// Fixing the inputs removes symbolic growth before the late failure.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned a, b, n;
static void run(unsigned x) {
  while (1) {
    a = a + x;
    b = b ^ (x + a);
    if (++n == 40)
      reach_error();
  }
}
int main(void) {
  if (__VERIFIER_nondet_uint())
    run(__VERIFIER_nondet_uint());
  else
    while (__VERIFIER_nondet_uint())
      ++n;
}
