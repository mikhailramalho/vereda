// A symbolic exit can violate a mask that holds for all earlier exits.
// RUN: --incremental-bmc --k-step 2 --max-k-step 129 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned x = 5;
  for (unsigned i = 0; i < 127 && __VERIFIER_nondet_uint(); ++i) {
    x += 8;
    if (i == 87)
      x ^= __VERIFIER_nondet_uint();
  }
  if ((x & 5) != 5)
    reach_error();
  return 0;
}
