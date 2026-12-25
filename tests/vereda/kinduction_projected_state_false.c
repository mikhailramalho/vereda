// RUN: -m32 --property unreach-call --k-induction --max-k-step 5
// RUN: -m64 --property unreach-call --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// The unprojected register can change the recurrence at any visit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 0, y = 0, z = 0;
  for (;;) {
    if (x > 2 && y != x * ~x)
      reach_error();
    ++x;
    y -= 2 * x + z;
    z = __VERIFIER_nondet_uint();
  }
}
