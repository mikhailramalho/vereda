// A static local in a callee saturates at 10 and then sends state 0 into
// the 1/2 cycle that reaches the error; the compared states repeat before
// that, so the simple-path step must not prove the program.
// RUN: -m32 --k-induction --simple-path --max-k-step 16
// RUN: -m64 --k-induction --simple-path --max-k-step 16
// RUN: -m32 --k-induction --lazy-simple-path --max-k-step 16
// RUN: -m64 --k-induction --lazy-simple-path --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
static unsigned state;
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int tick(int b) { static int n; if (b && n < 10) n++; return n; }
static void react(int input) {
  if (state == 2 && input == 1)
    reach_error();
  if (state == 0)
    state = (tick(0)) >= 10 ? 1 : 3;
  else if (state == 3)
    state = 0;
  else if (state == 1)
    state = 2;
  else
    state = 1;
  tick(1);
}
int main(void) {
  for (;;)
    react(__VERIFIER_nondet_int());
}
