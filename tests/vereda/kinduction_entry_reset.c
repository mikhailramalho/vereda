// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// The second dispatch can reach two after the reset.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
unsigned char counter;
static void dispatch(void) {
  while (__VERIFIER_nondet_uint()) {
    if (counter < 255) ++counter;
  }
}
int main(void) {
  counter = 10;
  dispatch();
  counter = 0;
  dispatch();
  if (counter == 2) reach_error();
}
