// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
static int state;
static void step(int x) { state = (state + x) % 3; }
int main(void) {
  // A repeated helper state cannot remove the caller’s exit.
  for (int i = 0; i != 3; ++i) {
    int x;
    x = __VERIFIER_nondet_int();
    if (x != 1 && x != 4)
      return 0;
    step(x);
  }
}
