// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Nothing may lock a mutex whose mtx_init failed.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static int count;
static int worker(void *arg) {
  mtx_lock(&m);
  count++;
  mtx_unlock(&m);
  return 0;
}
int main(void) {
  thrd_t t;
  mtx_init(&m, mtx_plain);
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  worker(0);
  thrd_join(t, 0);
  if (count != 2) reach_error();
  return 0;
}
