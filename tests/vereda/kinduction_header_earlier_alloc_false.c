// RUN: -m32 --k-induction --max-k-step 6 --property unreach-call --force-malloc-success
// RUN: -m64 --k-induction --max-k-step 6 --property unreach-call --force-malloc-success
// EXPECT: ^FALSE_REACH$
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
