// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each dispatch takes its own snapshot after the arbitrary reset.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
unsigned char counter;
static void dispatch(void) {
  unsigned char start = counter;
  while (__VERIFIER_nondet_uint()) {
    unsigned char delta = __VERIFIER_nondet_uint();
    if (counter + delta < 256) counter += delta;
    while (__VERIFIER_nondet_uint()) {
      if (counter < 255) ++counter;
    }
  }
  if (counter < start) reach_error();
}
int main(void) {
  counter = __VERIFIER_nondet_uint();
  dispatch();
  counter = __VERIFIER_nondet_uint();
  dispatch();
}
