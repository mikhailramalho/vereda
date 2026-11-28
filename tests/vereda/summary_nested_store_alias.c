// A reduction reading an earlier output element depends on prior iterations.
// RUN: --unwind 4
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
extern void __VERIFIER_assert(int);
static unsigned out[16] = {1};
int main(void) {
  for (size_t i = 1; i < 16; ++i) {
    unsigned sum = 0;
    for (size_t k = 0; k < 3; ++k)
      sum += out[i - 1];
    out[i] = sum;
  }
  __VERIFIER_assert(out[15] == 14348907);
}
