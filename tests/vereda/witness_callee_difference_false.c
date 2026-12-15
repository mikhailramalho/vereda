// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// Mixed-width cells have a relational backedge state and a different initializer.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
void __VERIFIER_assert(int cond) {
  if (!cond)
    reach_error();
}
unsigned char u = 1;
unsigned char *u_Pointer = &u;
unsigned short w = 0;
unsigned short *w_Pointer = &w;
void updateVariables(void) {
  *u_Pointer = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(*u_Pointer <= 100);
}
void step(void) { *w_Pointer = *u_Pointer + 3; }
int property(void) { return *w_Pointer >= 3 && *w_Pointer <= 102; }
int main(void) {
  while (1) {
    updateVariables();
    step();
    __VERIFIER_assert(property());
  }
}
