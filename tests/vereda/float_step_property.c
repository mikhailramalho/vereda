// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
extern float __VERIFIER_nondet_float(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

static float x, y, chosen, result;
static void step(void) {
  x = __VERIFIER_nondet_float();
  y = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= -1000.0f && x <= 1000.0f);
  __VERIFIER_assume(y >= -1000.0f && y <= 1000.0f);
  chosen = x > y ? x : y;
  result = chosen - 256.4f;
}
static int property(void) {
  float again = x > y ? x : y;
  return result == again + -256.4f;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    step();
    if (!property())
      reach_error();
  }
  return 0;
}
