// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 7 --witness -
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 7 --witness -
// EXPECT: Resuming main
// EXPECT: Summarised
// EXPECT: value: "\\\\result == 1000"
// EXPECT: type: "target"
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unreplayed
// The helper needs more visits than the initial bound allows. By the
// time it finishes, the outer loop has a concrete prefix and the check
// can only fail on the last partial visit.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned count(unsigned v) {
  unsigned s = 0;
  for (unsigned j = 0; j < 3; ++j)
    s += v & 1;
  return s;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000)
    return 0;
  for (unsigned i = 0;; ++i) {
    if (count(1) + i == 1003)
      reach_error();
    if (i == n)
      break;
  }
}
