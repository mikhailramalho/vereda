// The integer relation lattice must retain c == a+b through wrapping sums.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned char c = 0, b = 0, a = 0;
  while (__VERIFIER_nondet_uint()) {
    c += 3;
    b += 2;
    a += 1;
  }
  if (c != (unsigned char)(a+b)) reach_error();
  return 0;
}
