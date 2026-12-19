// RUN: --k-induction --max-k-step 128 --property-file %S/properties/unreach-call.prp
// EXPECT: Extracted exact scalar PDR system
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned char x = __VERIFIER_nondet_uint() & 15, y = x;
  while (__VERIFIER_nondet_uint() & 1) {
    unsigned d = __VERIFIER_nondet_uint() & 3;
    x = (x + d) & 15;
    y = (y + d) & 15;
    if (x != y) reach_error();
  }
  return 0;
}
