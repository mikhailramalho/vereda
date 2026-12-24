// The low bits of two different nonlinear updates agree when x == y.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property unreach-call
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
    y = ((y ^ n) + 1) & 255;
  }
}
