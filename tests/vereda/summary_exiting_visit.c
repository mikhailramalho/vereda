// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
// Both sides of the branch precede the exiting test. The exit PHI
// needs the incremented value of i on the final visit.
int main(void) {
  unsigned i = 0;
  for (;;) {
    if ((i & 1) && i > 100000)
      reach_error();
    if (++i == 100000)
      break;
  }
  if (i != 100000)
    reach_error();
}
