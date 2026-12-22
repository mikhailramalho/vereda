// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// One input closes immediately. Another reaches the error after two steps.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int x, y;
static __attribute__((noinline)) void step(int input) {
  if (input == 2)
    y = x;
  if (input == 1)
    x = 1;
}

int main(void) {
  for (;;) {
    int input = __VERIFIER_nondet_int();
    if (input != 0 && input != 1 && input != 2)
      return 0;
    step(input);
    if (y)
      reach_error();
  }
}
