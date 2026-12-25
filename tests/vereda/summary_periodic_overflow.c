// RUN: -m32 --property unreach-call --ub-signed-overflow-check --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --ub-signed-overflow-check --incremental-bmc --max-k-step 6
// EXPECT-NOT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
// With signed overflow instrumentation the path stops before the target.
int main(void) {
  int i = 2147483646;
  for (;;)
    if (++i == -2147483647)
      reach_error();
}
