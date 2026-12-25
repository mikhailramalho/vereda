// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1 --witness -
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1 --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"
// EXPECT-NOT: type: "branching"
extern void reach_error(void);
// The last possible iteration in a full 64-bit period wraps to zero.
int main(void) {
  unsigned long long i = 0;
  for (;;)
    if (++i == 0)
      reach_error();
}
