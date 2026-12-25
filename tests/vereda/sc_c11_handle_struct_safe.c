// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A copied structure keeps the handle in it, and its other fields stay plain
// numbers.
#include <threads.h>
#include <string.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
struct job { long number; thrd_t thread; long more[2]; };
static int same(struct job *j, thrd_t t) { return j->number == 1 && thrd_equal(j->thread, t); }
static int ok;
static int worker(void *arg) {
  struct job j, copy;
  j.number = 1;
  j.thread = thrd_current();
  copy = j;
  ok = same(&copy, thrd_current()) && copy.number == 1;
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (!ok) reach_error();
  return 0;
}
