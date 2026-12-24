// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Candidate input replay diverged
// EXPECT: ^FALSE_REACH$
// A fresh choice forks in the deepest frame. Each distinct caller
// restores its own value after the callee returns and updates a global.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned state, square;
__attribute__((noinline)) static unsigned leaf(unsigned x) {
  if (__VERIFIER_nondet_int() == 17)
    state = x + square;
  return state;
}
#define FRAME(I, NEXT)                                                         \
  __attribute__((noinline)) static unsigned f##I(unsigned x) {                  \
    unsigned saved = state;                                                    \
    return NEXT(x + 1) + saved;                                                \
  }
#define GROUP(G, NEXT)                                                         \
  FRAME(G##0, NEXT) FRAME(G##1, f##G##0) FRAME(G##2, f##G##1)                  \
  FRAME(G##3, f##G##2) FRAME(G##4, f##G##3) FRAME(G##5, f##G##4)               \
  FRAME(G##6, f##G##5) FRAME(G##7, f##G##6) FRAME(G##8, f##G##7)
GROUP(1, leaf)
GROUP(2, f18)
GROUP(3, f28)
GROUP(4, f38)
int main(void) {
  state = 1;
  for (;;) {
    unsigned y = f48(0);
    square = y * y;
    if (square == 72 * 72)
      reach_error();
  }
}
