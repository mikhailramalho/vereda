// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// The shape of SV-COMP's hardness wrapper tasks: each global has a pointer
// global to it, and the loop's callees read and write the globals through
// those. Nothing writes the pointer globals, so every callee load of one
// gives the value the loop started with, and the inductive step havocs only
// the objects they point to; the base case finds w = 101.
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
void step(void) { *w_Pointer = *u_Pointer + 1; }
int property(void) { return *w_Pointer >= 1 && *w_Pointer <= 100; }
int main(void) {
  while (1) {
    updateVariables();
    step();
    __VERIFIER_assert(property());
  }
}
