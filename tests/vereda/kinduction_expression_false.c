// RUN: -m32 --incremental-bmc --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 3, y = 7, z = 5;
  for (unsigned i = 0; i != 4; ++i) {
    unsigned u = __VERIFIER_nondet_uint() & 15;
    unsigned v = __VERIFIER_nondet_uint() & 15;
    y += x * z - u * v + 7;
    x = u;
    z = v;
    if (i == 2 && __VERIFIER_nondet_uint())
      ++y;
  }
  if (x * z + y != 50)
    reach_error();
}
