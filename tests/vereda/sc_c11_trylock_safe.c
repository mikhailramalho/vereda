// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A mutex another thread holds gives thrd_busy, and thrd_timedout after the
// deadline. A recursive mutex can be taken again by its owner.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m, r;
static int held, again, late;
static int worker(void *arg) {
  struct timespec past = {0, 0};
  held = mtx_trylock(&m);
  again = mtx_trylock(&r);
  late = mtx_timedlock(&m, &past);
  return 0;
}
int main(void) {
  thrd_t t;
  if (mtx_init(&m, mtx_timed) != thrd_success) return 0;
  if (mtx_init(&r, mtx_plain | mtx_recursive) != thrd_success) return 0;
  mtx_lock(&m);
  mtx_lock(&r);
  if (mtx_trylock(&r) != thrd_success) reach_error();
  mtx_unlock(&r);
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  mtx_unlock(&r);
  mtx_unlock(&m);
  if (held != thrd_busy || again != thrd_busy || late != thrd_timedout) reach_error();
  return 0;
}
