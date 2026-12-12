// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of kinduction_guard_memcpy_false: every copy leaves value below
// 6, so the step proves it from any value. The step does not relate a
// copied value to i, so a bound on value is checked.
extern void __VERIFIER_error(void);
#include <string.h>
static unsigned value;
static unsigned bytes = sizeof(unsigned);
int main(void) {
  unsigned next = 0;
  for (unsigned i = 0; i < 100; ++i) {
    next = (value + 1) % 6;
    memcpy(&value, &next, bytes);
    if (value == 6) __VERIFIER_error();
  }
}
