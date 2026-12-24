// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Candidate input replay diverged
// EXPECT-NOT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// Widening admits the impossible square 2. Following only the counter
// branch then hides the one-step error on the alternate input.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned x, square, flag;
__attribute__((noinline)) void step(int n) {
  if (n == 1) {
    ++x;
    square = x * x;
  } else if (n == 2) {
    flag = 1;
  } else {
    flag = 2;
  }
}
int main(void) {
  for (;;) {
    if (square == 2 || flag == 1) reach_error();
    int n = __VERIFIER_nondet_int();
    if (n < 1 || n > 3) return 0;
    step(n);
  }
}
