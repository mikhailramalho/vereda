// RUN: --k-induction --max-k-step 128 --property-file %S/properties/unreach-call.prp
// EXPECT: PDR query credits:
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 128$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The program is safe (also checked natively), but this bound does not earn
// enough base-query credit to complete the relational PDR proof.
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint();
extern void reach_error(void);
int main(void) {
  unsigned char x = 0, y = 0;
  while (__VERIFIER_nondet_uint() & 1) {
    if (x < y) reach_error();
    unsigned input = __VERIFIER_nondet_uint();
    unsigned char less = x < y, greater = x > y;
    unsigned char shift = (~input & greater) & 1;
    unsigned char nx = shift ? 7 + (x >> 1) :
        less ? x : ((y == x) | (x != 15)) ? x + 1 : y;
    unsigned char ny = shift ? y :
        ((~greater | (x != 15)) & 1) ? y + 1 : x;
    x = nx & 15;
    y = ny & 15;
  }
  return 0;
}
