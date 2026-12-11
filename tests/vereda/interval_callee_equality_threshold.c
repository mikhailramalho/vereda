// RUN: --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @level in \[0,3\)
// EXPECT-NOT: Loop invariant candidate @mode in \[9,13\)
// EXPECT: Proved by k-induction at bound 1
// Cross-function global-cell widening thresholds come from ordered comparisons
// (<, <=, >, >=), not equality or switch cases. Here level is bounded by
// ordered tests in rise and lower so it keeps [0,3), whereas mode is only
// dispatched on equality in transition and is not tightened to [9,13).
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int level = 1;
int running = 0;
int mode = 10;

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

void transition(int input) {
  if (mode == 10 && input == 1)
    mode = 11;
  else if (mode == 11 && input == 2)
    mode = 12;
  else if (mode == 12 && input == 3)
    mode = 9;
  else if (mode == 9 && input == 4)
    mode = 10;
}

void step(int input) {
  int before = running;
  transition(input);
  if (running)
    lower();
  if (!running && high() && __VERIFIER_nondet_int())
    running = 1;
  assert(get() == 2 || !running || before);
}

int main(void) {
  while (1) {
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 2 && input != 3 && input != 4 && input != 5 &&
        input != 6)
      return -2;
    if (__VERIFIER_nondet_int())
      rise();
    step(input);
  }
  return 0;
}
