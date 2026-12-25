// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1 --witness -
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1 --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value: "\\\\result == 3"
// EXPECT: type: "target"
// EXPECT-NOT: type: "branching"
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
// The prefix determines the sequence of all subsequent visits.
int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i == 3);
  for (;;) {
    if (i == 100001)
      reach_error();
    i += 2;
  }
}
