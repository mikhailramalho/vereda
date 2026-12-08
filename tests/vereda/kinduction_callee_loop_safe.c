// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// The one loop is in a callee of a callee. The assertion after the calls
// holds only for the exit of the checked iteration: an exit from an assumed
// iteration, from any state, must not reach it.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned x;
static void count(void) {
  x = 0;
  while (x < 100)
    x += __VERIFIER_nondet_uint() & 1;
}
static void run(void) { count(); }
int main(void) {
  run();
  __VERIFIER_assert(x == 100);
}
