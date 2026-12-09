// A scalar memory candidate in a reachable callee names its global.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s;
static void count(void) {
  while (__VERIFIER_nondet_uint()) {
    if (s == 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
int main(void) { count(); }
