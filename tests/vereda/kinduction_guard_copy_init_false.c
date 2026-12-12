// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops --ub-uninit-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: use of uninitialized variable: x
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// memcpy copies uninitialised bytes into x in a loop with a pointer phi; the
// havoc must not keep x initialised just because it was before the loop.
#include <string.h>
struct pair { long long first, second; };
static long long cells[2];
int main(void) {
  struct pair u;
  struct pair x = {0, 0};
  long long *p = &cells[0];
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 0) memcpy(&x, &u, sizeof x);
    if (i == 5 && x.first == 7) return 1;
    p = p == &cells[0] ? &cells[1] : &cells[0];
  }
  return (int)*p;
}
