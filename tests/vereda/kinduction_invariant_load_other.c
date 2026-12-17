// RUN: --property unreach-call --k-induction --max-k-step 3
// RUN: --property unreach-call --no-incremental-bmc
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
unsigned mode = 7;
void check(void) {
  if (mode < 7)
    reach_error();
}
int main(void) {
  check();
  if (__VERIFIER_nondet_int())
    reach_error();
}
