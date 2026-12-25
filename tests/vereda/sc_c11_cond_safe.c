// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A condition wait gives the mutex up and takes it again.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static cnd_t c;
static int ready, value;
static int worker(void *arg) {
  mtx_lock(&m);
  value = 5;
  ready = 1;
  cnd_signal(&c);
  mtx_unlock(&m);
  return 0;
}
int main(void) {
  thrd_t t;
  if (mtx_init(&m, mtx_plain) != thrd_success) return 0;
  if (cnd_init(&c) != thrd_success) return 0;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  mtx_lock(&m);
  if (!ready) cnd_wait(&c, &m);
  if (ready && value != 5) reach_error();
  mtx_unlock(&m);
  thrd_join(t, 0);
  cnd_destroy(&c);
  mtx_destroy(&m);
  return 0;
}
