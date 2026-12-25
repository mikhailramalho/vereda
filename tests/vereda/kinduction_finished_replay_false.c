// RUN: -m32 --property unreach-call --k-induction --incremental-bmc --k-step 2 --no-scalar-reachability
// RUN: -m64 --property unreach-call --k-induction --incremental-bmc --k-step 2 --no-scalar-reachability
// EXPECT: Checking base bound k = 15 during finished loop replay
// EXPECT: ^VERIFICATION FAILED$
// The base finishes setup in its first walk. The step replays that
// call before checking a different, finite loop. The fifteenth visit
// to the latter can reach the error, so the base may end the replay.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static unsigned setup(unsigned x) {
  for (unsigned i = 0; i < 8; ++i)
    x ^= (x << 1);
  return x;
}

int main(void) {
  unsigned x = setup(__VERIFIER_nondet_uint());
  for (unsigned i = 0; i < 15; i++) {
    if (!__VERIFIER_nondet_uint())
      break;
    x += __VERIFIER_nondet_uint();
    if (i == 14 && x == 42)
      reach_error();
  }
}
