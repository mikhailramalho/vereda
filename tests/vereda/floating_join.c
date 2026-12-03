// Larger floating-point PHIs preserve NaNs, infinities and signed zeros.
// RUN:
// RUN: -m32
// RUN: -DSINGLE
// RUN: -DSINGLE -m32
// RUN: -DSTATES=5
// RUN: -DSTATES=4
// EXPECT: ^VERIFICATION SUCCESSFUL$
#ifndef STATES
#define STATES 6
#endif
#ifdef SINGLE
typedef float real;
extern float __VERIFIER_nondet_float(void);
#define VALUE __VERIFIER_nondet_float
#else
typedef double real;
extern double __VERIFIER_nondet_double(void);
#define VALUE __VERIFIER_nondet_double
#endif
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

__attribute__((noinline)) real choose(unsigned mode, real x) {
  if (mode == 0) return x;
  if (mode == 1) return -x;
  if (mode == 2) return 0.0;
#if STATES > 4
  if (mode == 3) return -0.0;
#if STATES > 5
  if (mode == 4) return __builtin_inf();
  return __builtin_nan("");
#else
  return __builtin_inf();
#endif
#else
  return -0.0;
#endif
}

int main(void) {
  unsigned mode = __VERIFIER_nondet_uint() % STATES;
  real x = VALUE();
  __VERIFIER_assume(x == x);
  real y = choose(mode, x);
  int ok;
  if (mode == 0) ok = y == x && !!__builtin_signbit(y) == !!__builtin_signbit(x);
  else if (mode == 1) ok = y == -x && !!__builtin_signbit(y) != !!__builtin_signbit(x);
  else if (mode == 2) ok = y == 0 && !__builtin_signbit(y);
  else if (mode == 3) ok = y == 0 && __builtin_signbit(y);
  else if (mode == 4) ok = y == __builtin_inf();
  else ok = __builtin_isnan(y);
#ifdef INVERT
  __VERIFIER_assert(mode != FAIL_MODE || !ok);
#else
  __VERIFIER_assert(ok);
#endif
}
