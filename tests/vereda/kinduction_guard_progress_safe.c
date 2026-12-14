// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
// The header must forget the bytes written by nondet_memory.
// The assume selects a concrete execution that increments value.
extern void __VERIFIER_nondet_memory(void *, unsigned long);
extern void __VERIFIER_assume(int);
static unsigned value;
int main(void) {
  for (unsigned i = 0; i < 5; ++i) {
    unsigned previous = value;
    __VERIFIER_nondet_memory(&value, sizeof value);
    __VERIFIER_assume(value == previous + 1);
    if (value == 6) reach_error();
  }
  return 0;
}
