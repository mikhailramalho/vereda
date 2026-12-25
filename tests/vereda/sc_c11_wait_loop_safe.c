// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The wait may return any number of times before the flag is set.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static cnd_t c;
static int g;
static int worker(void *arg) {
  mtx_lock(&m);
  g = 1;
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
  while (!g) cnd_wait(&c, &m);
  mtx_unlock(&m);
  if (g != 1) reach_error();
  thrd_join(t, 0);
  return 0;
}
