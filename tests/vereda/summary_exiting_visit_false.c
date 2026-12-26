// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
// Only the final visit can fail, before the branch leaves the loop.
int main(void) {
  unsigned i = 0;
  for (;;) {
    if (i == 99999)
      reach_error();
    if (++i == 100000)
      break;
  }
}
