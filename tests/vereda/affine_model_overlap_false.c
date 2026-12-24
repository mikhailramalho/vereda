// The last update can break the proposed sum after the first iteration.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned char x = 0;
  unsigned short y = 0;
  unsigned z = 255;
  for (;;) {
    if (x < y || y + z > 255)
      reach_error();
    unsigned n = __VERIFIER_nondet_uint();
    x = (x ^ n) + 1;
    y = ((y ^ n) + 1) & 255;
    z = 255 - ((((255 - z) ^ n) + 1) & 255) + (z == 17);
  }
}
