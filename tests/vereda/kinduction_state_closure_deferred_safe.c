// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
// Widening admits 2. Exact closure must exhaust the finite cycle.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned x, square;
static __attribute__((noinline)) void advance(void) {
  x = (x + 1) % 10;
  square = x * x;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    advance();
    if (square == 2) reach_error();
  }
  return 0;
}
