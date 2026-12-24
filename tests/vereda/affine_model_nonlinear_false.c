// The high byte can become set after an unsigned wrapping update.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned char x = 0;
  unsigned short y = 0;
  for (;;) {
    if (x < y)
      reach_error();
    unsigned n = __VERIFIER_nondet_uint();
    x = (x ^ n) + 1;
    y = ((y ^ n) + 1) & 511;
  }
}
