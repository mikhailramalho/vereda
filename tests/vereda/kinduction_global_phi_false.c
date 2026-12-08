// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// The shape of SV-COMP's hardness tasks: a while (1) loop over scalar
// globals, where clang turns max(u, v) into a phi of the two globals'
// addresses feeding one load. Following that phi, the globals still hold no
// pointers, so the inductive step havocs them; the base case finds w = 101.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
unsigned char u = 1, v = 2;
unsigned short w = 0;
float f = 1.0f, g = 2.0f, h = 0.0f;
void updateVariables(void) {
  u = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(u <= 100);
  v = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(v <= 100);
  f = __VERIFIER_nondet_float();
  __VERIFIER_assume(f >= 0.0f && f <= 1.0f);
}
void step(void) {
  w = (u > v ? u : v) + 1;
  h = f < g ? f : g;
}
int property(void) { return w >= 1 && w <= 100 && h <= 1.0f; }
int main(void) {
  while (1) {
    updateVariables();
    step();
    __VERIFIER_assert(property());
  }
}
