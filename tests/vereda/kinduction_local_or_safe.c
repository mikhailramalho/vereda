// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 8
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 8
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned state = 2;
static void step(void) {
  union { unsigned word; unsigned char bytes[4]; } r;
  r.word = 0;
  // The aligned address OR one is exactly its address plus one.
  *(unsigned char *)((unsigned long)&r | 1UL) = 2;
  state = r.bytes[1];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2) reach_error();
  }
  return 0;
}
