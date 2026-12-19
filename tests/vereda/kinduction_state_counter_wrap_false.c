// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: ^FALSE_REACH$
// Widening must include the wrap back to zero.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned tick = ~4u, started;
static __attribute__((noinline)) void advance(void) {
  started = 1;
  ++tick;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    advance();
    if (started && !tick)
      reach_error();
  }
}
