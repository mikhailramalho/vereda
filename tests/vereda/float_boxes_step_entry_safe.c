// RUN: --property unreach-call --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Float boxes: reached
// The step needs the bound counter >= start, which it proposes from a model of
// a failing property. Boxes find that failure first, so their point has to be
// extended to such a model.
extern unsigned __VERIFIER_nondet_uint(void);
extern float __VERIFIER_nondet_float(void);
extern void abort(void);
extern void reach_error(void);
unsigned char counter;
float f;
static void dispatch(void) {
  unsigned char start = counter;
  while (__VERIFIER_nondet_uint()) {
    unsigned char delta = __VERIFIER_nondet_uint();
    if (counter + delta < 256)
      counter += delta;
    float x = __VERIFIER_nondet_float();
    if (!(x >= 0.0f && x <= 1.0f))
      abort();
    f = x * x * 0.5f;
  }
  if (f * 0.0f + counter < start) {
    reach_error();
    abort();
  }
}
int main(void) {
  counter = __VERIFIER_nondet_uint();
  dispatch();
  counter = __VERIFIER_nondet_uint();
  dispatch();
}
