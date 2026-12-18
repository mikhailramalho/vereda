// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_abort(); }

int main(void) {
  unsigned word = 0;
  unsigned char byte = 1;
  _Bool valid = 0;
  for (;;) {
    // The property computes an order test, not the needed equality.
    if (__VERIFIER_nondet_uint() && valid && (unsigned)byte + 256 - ((word >> 9) & 255) > 256)
      reach_error();
    if (__VERIFIER_nondet_uint()) {
      valid = __VERIFIER_nondet_uint() & 1;
      unsigned input = __VERIFIER_nondet_uint();
      word = valid ? input : 0;
      byte = valid ? input >> 9 : 1;
    }
  }
}
