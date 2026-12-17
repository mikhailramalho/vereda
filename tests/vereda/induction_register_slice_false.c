// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate if
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_abort(); }

int main(void) {
  unsigned word = 0;
  unsigned char byte = 1;
  _Bool valid = 0;
  for (;;) {
    if (__VERIFIER_nondet_uint() && valid && byte != (unsigned char)(word >> 9))
      reach_error();
    if (__VERIFIER_nondet_uint()) {
      valid = __VERIFIER_nondet_uint() & 1;
      word = __VERIFIER_nondet_uint();
      byte = valid ? (word >> 9) + 1 : 1;
    }
  }
}
