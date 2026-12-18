// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
unsigned char left, right;
static void dispatch(void) {
  while (__VERIFIER_nondet_uint()) {
    if (left && right) {
      --left;
      --right;
    }
  }
  if (!left && !right) reach_error();
}
int main(void) {
  left = right = 2;
  dispatch();
  left = right = 2;
  dispatch();
}
