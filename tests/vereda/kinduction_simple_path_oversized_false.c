// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 5
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Choosing the same index four times reaches the error. Failing to
// materialize a complete snapshot must never imply a repeated state.
unsigned char counts[8192];
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() & 8191;
    if (counts[i] == 3)
      reach_error();
    ++counts[i];
  }
}
