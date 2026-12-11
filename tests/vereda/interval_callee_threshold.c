// RUN: --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @level in \[0,3\)
// EXPECT: Proved by k-induction at bound 1
// The loop in main never ends, so only an invariant proves it: level stays in
// [0,2]. Its bounds are tested in rise, lower and high only, none of which
// main compares with, so widening level at main's loop header, and as the
// input of each callee, has to stop at a constant another function tests.
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int level = 1;
int running = 0;
void rise(void) {
  if (level < 2)
    level = level + 1;
}
void lower(void) {
  if (level > 0)
    level = level - 1;
}
int get(void) { return level; }
int high(void) { return !(level < 2); }
void step(void) {
  int before = running;
  if (running)
    lower();
  if (!running && high() && __VERIFIER_nondet_int())
    running = 1;
  assert(get() == 2 || !running || before);
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  while (n) {
    if (__VERIFIER_nondet_int())
      rise();
    step();
  }
  return 0;
}
