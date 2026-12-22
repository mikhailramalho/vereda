// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: Replaying a candidate input cycle
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
static int state;
static void step(int x) { state = (state + x) % 3; }
int main(void) {
  int x;
  while (1) {
    x = __VERIFIER_nondet_int();
    if (x != 1 && x != 4)
      return 0;
    step(x);
  }
}
