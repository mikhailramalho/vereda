// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 12
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 12
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// The deterministic branch can reach the violation before another
// base query extends the loop with fresh input on the other branch.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned round_count;
static void test(unsigned n) {
  if (n == 7)
    reach_error();
}
static void run(void) {
  while (1)
    test(++round_count);
}
int main(void) {
  if (__VERIFIER_nondet_uint())
    run();
  else
    while (__VERIFIER_nondet_uint())
      ++round_count;
}
