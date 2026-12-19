// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) void advance(int input) {
  if (input == 1) {
    x = 3;
    y = 9;
  } else if (input == 2) {
    x = 9;
    y = 3;
  } else {
    reach_error();
  }
}

int main(void) {
  for (;;) {
    if (x == 9 && y == 9)
      reach_error();
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 2)
      return 0;
    advance(input);
  }
}
