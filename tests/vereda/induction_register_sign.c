// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_abort(); }

int main(void) {
  int word = 0;
  signed char byte = 1;
  _Bool valid = 0;
  for (;;) {
    if (__VERIFIER_nondet_uint() && valid && word != (int)byte)
      reach_error();
    if (__VERIFIER_nondet_uint()) {
      valid = __VERIFIER_nondet_uint() & 1;
      byte = __VERIFIER_nondet_uint();
      word = valid ? byte : 0;
    }
  }
}
