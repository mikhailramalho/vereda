// Every remainder guess for the witness is wrong. Once all are dropped, the
// extra step must not prove the program a second time.
// RUN: --property unreach-call --incremental-bmc --k-induction --witness=witness.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Witness replay: refuted candidate
// EXPECT-NOT: Witness replay: Inductive step k = \d+ holds
extern void reach_error(void);
int main(void) {
  unsigned n = 0, twos = 0;
  while (n < 1000000) {
    if (n % 2 == 0)
      ++twos;
    if (n > 1000000 || twos > n + 1)
      reach_error();
    ++n;
  }
  if (n != 1000000)
    reach_error();
  return 0;
}
