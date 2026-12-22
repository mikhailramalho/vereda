// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The twin of termination_lasso_call_false that always ends: only step
// writes fuel, and no block of main's loop stores anything, so the state at
// the loop header repeats unless the callee's stores are part of it (#1372).
extern int __VERIFIER_nondet_int(void);
extern void exit(int);
unsigned state = 1, fuel = 5;
static int step(int input) {
  fuel = fuel - 1;
  if (fuel == 0)
    exit(0);
  if (input == 1 && state == 1)
    state = 2;
  else if (input == 2 && state == 2)
    state = 1;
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
