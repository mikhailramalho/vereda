// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// cnd_timedwait past its deadline gives thrd_timedout.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static cnd_t c;
static int worker(void *arg) { return 0; }
int main(void) {
  thrd_t t;
  struct timespec past = {0, 0};
  if (mtx_init(&m, mtx_plain) != thrd_success) return 0;
  if (cnd_init(&c) != thrd_success) return 0;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  mtx_lock(&m);
  int r = cnd_timedwait(&c, &m, &past);
  mtx_unlock(&m);
  thrd_join(t, 0);
  if (r != thrd_success && r != thrd_timedout) reach_error();
  return 0;
}
