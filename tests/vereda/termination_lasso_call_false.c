// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --property-file %S/properties/termination.prp --incremental-bmc
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A reactive machine (the shape of eca-rers2012): the loop is in main, the
// state in globals only step writes. Input 3 ends the run through exit and
// an input out of range through return, but alternating 1 and 2 repeats the
// state at the loop header for ever (#1372).
extern int __VERIFIER_nondet_int(void);
extern void exit(int);
unsigned state = 1, visits;
static int step(int input) {
  if (state == 3)
    exit(0);
  if (input == 1 && state == 1) {
    state = 2;
    return 10;
  }
  if (input == 2 && state == 2) {
    state = 1;
    return 20;
  }
  if (input == 3) {
    visits = visits + 1;
    state = 3;
    return 30;
  }
  return -2;
}
int main(void) {
  int output = -1;
  while (1) {
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 2 && input != 3)
      return -2;
    output = step(input);
  }
}
