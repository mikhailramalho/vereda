// RUN: -m32 --k-induction --max-k-step 6 --force-malloc-success --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 6 --force-malloc-success --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^FAILED CHECK: assertion$
// make() also runs inside the loop. Its earlier result still points to
// a concrete object, which must change on the iteration before the check.
#include <stdlib.h>
extern void reach_error(void);
int other, *slot = &other;
__attribute__((noinline)) int *make(void) { return malloc(sizeof(int)); }
int main(void) {
  int *first = make();
  if (!first) return 0;
  *first = 0;
  for (unsigned i = 0;; ++i) {
    if (i == 3 && *first) reach_error();
    if (i == 1) slot = first;
    if (i == 2) *slot = 1;
    if (i == 4) slot = make();
  }
}
