// RUN: --k-induction --max-k-step 6 --max-inductive-step 0
// EXPECT: ^VERIFICATION UNKNOWN:
// EXPECT-NOT: Proved by k-induction
// The step would prove this at bound 1 (kinduction_property_file.c); with
// no bound allowed for it, the base case alone cannot finish the loop.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int s = 0;
  while (__VERIFIER_nondet_int()) {
    if (s == 0) s = 1;
    else if (s == 1) s = 2;
    else s = 1;
    if (s == 3) reach_error();
  }
  return 0;
}
