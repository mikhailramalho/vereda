// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: k-induction with allocation in the loop or its calls
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned long saved;
static void step(void) {
  union { unsigned word; unsigned char bytes[4]; } r;
  r.word = 0;
  saved = (unsigned long)&r | 1UL;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (!saved) reach_error();
  }
  return 0;
}
