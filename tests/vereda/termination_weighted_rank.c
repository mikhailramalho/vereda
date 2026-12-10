// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// RUN: -m32 -DSIGNED --property termination --max-k-step 4
// RUN: -m64 -DSIGNED --property termination --max-k-step 4
// RUN: -m32 -DCOEFFICIENT=17 --property termination --max-k-step 4
// RUN: -m64 -DCOEFFICIENT=17 --property termination --max-k-step 4
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// Every continuing iteration decreases COEFFICIENT*x+y by one.
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef SIGNED
typedef int value;
#else
typedef unsigned value;
#endif
#ifndef COEFFICIENT
#define COEFFICIENT 3
#endif
int main(void) {
  value x = __VERIFIER_nondet_uint() % 11;
  value y = __VERIFIER_nondet_uint() % 11;
#ifdef SIGNED
  while (x >= 0 && y >= 0 && x < 200 && y < 200 && COEFFICIENT*x + y > 5) {
#else
  while (x < 200 && y < 200 && COEFFICIENT*x + y > 5) {
#endif
    if (__VERIFIER_nondet_uint()) { --x; y += COEFFICIENT - 1; }
    else { ++x; y -= COEFFICIENT + 1; }
  }
}
