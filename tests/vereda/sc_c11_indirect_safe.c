// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A start routine from a table, and thrd_join through a pointer.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int one(void *arg) { return 1; }
static int two(void *arg) { return 2; }
static int spawn(thrd_t *t, thrd_start_t start) { return thrd_create(t, start, 0); }
int main(void) {
  thrd_start_t starts[2] = {one, two};
  int (*join)(thrd_t, int *) = thrd_join;
  int sum = 0;
  for (int i = 0; i < 2; ++i) {
    thrd_t t;
    int r = 0;
    if (spawn(&t, starts[i]) != thrd_success) return 0;
    join(t, &r);
    sum += r;
  }
  if (sum != 3) reach_error();
  return 0;
}
