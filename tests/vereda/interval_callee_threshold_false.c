// RUN: --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As interval_callee_threshold.c, but rise lets level reach 3, where the pump
// starts with level != 2.
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int level = 1;
int running = 0;
void rise(void) {
  if (level < 3)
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
