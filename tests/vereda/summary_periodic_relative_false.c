// RUN: -m32 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.2\]
// EXPECT: type: "target"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
// The first failing iteration depends on the input. Its distance from
// the unreachable second failure is constant.
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 65535;
  for (unsigned i = 0;; ++i) {
    if (i == n + 2)
      reach_error();
    if (i == n + 1)
      reach_error();
  }
}
