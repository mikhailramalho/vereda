// RUN: -m32 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.2\]
// EXPECT: type: "target"
// EXPECT-NOT: type: "branching"
extern void reach_error(void);
// The later failure is listed first. Only the earlier one is reachable.
int main(void) {
  for (unsigned i = 0;; ++i) {
    if (i == 99999)
      reach_error();
    if (i == 50000)
      reach_error();
  }
}
