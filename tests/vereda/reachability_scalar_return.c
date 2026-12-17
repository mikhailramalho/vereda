// RUN: --property unreach-call --incremental-bmc --max-k-step 2
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int phase;
void advance(void) {
  if (__VERIFIER_nondet_int())
    phase = 1;
}
int main(void) {
  if (phase != 0)
    reach_error();
  advance();
  if (phase != 0)
    reach_error();
}
