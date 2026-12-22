// Settling the pointer choices must preserve reachable violations.
// RUN: -m32 --unwind 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --unwind 4 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
struct table { unsigned *buckets; };
__attribute__((noinline)) static unsigned *reload(struct table *t) { return t->buckets; }
int main(void) {
  struct table *t = malloc(sizeof(*t));
  if (!t) return 0;
  t->buckets = malloc(32 * sizeof(*t->buckets));
  unsigned *loaded = reload(t);
  if (!loaded) return 0;
  memset(t->buckets, 0, 32 * sizeof(*t->buckets));
  for (unsigned i = 0; i < 3; ++i)
    ++t->buckets[i];
  if (t->buckets[0] >= 10) {
    char *p = malloc(t->buckets[0]);
    if (p) memset(p, 1, t->buckets[0]);
  }
  if (t->buckets[0] == 1) reach_error();
}
