// RUN: --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Unrelated joined stores must preserve the original float operands. Reading
// their bytes through the joined array hides the shared subtraction.
extern unsigned __VERIFIER_nondet_uint(void);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void abort(void);
void reach_error(void) { abort(); }

struct State {
  double x, y, result;
  unsigned a, b, c, d, e;
} state;

void step(void) {
  state.result = state.x - state.y;
  if (state.a * state.b < state.c) {
    state.d = 1;
  } else {
    state.d = 2;
  }
  if (state.e) {
    state.c = state.d;
  }
}

int main(void) {
  while (1) {
    state.x = __VERIFIER_nondet_double();
    state.y = __VERIFIER_nondet_double();
    __VERIFIER_assume(state.x >= -100 && state.x <= 100);
    __VERIFIER_assume(state.y >= -100 && state.y <= 100);
    state.a = __VERIFIER_nondet_uint();
    state.b = __VERIFIER_nondet_uint();
    state.c = __VERIFIER_nondet_uint();
    state.e = __VERIFIER_nondet_uint();
    step();
    if (state.result != state.x - state.y)
      reach_error();
  }
}
