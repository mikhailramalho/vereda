// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Dropped unsigned entry bound
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
unsigned char counter;
int main(void) {
  counter = 9;
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    --counter;
    x += 2;
    if (x & 1) reach_error();
  }
}
