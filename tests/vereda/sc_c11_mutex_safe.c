// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two threads add one to a counter. Without the mutex an update can be lost.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static int counter;
static int worker(void *arg) {
  mtx_lock(&m);
  int seen = counter;
  counter = seen + 1;
  mtx_unlock(&m);
  return 0;
}
int main(void) {
  thrd_t a, b;
  if (mtx_init(&m, mtx_plain) != thrd_success) return 0;
  if (thrd_create(&a, worker, 0) != thrd_success) return 0;
  if (thrd_create(&b, worker, 0) != thrd_success) return 0;
  thrd_join(a, 0);
  thrd_join(b, 0);
  if (counter != 2) reach_error();
  mtx_destroy(&m);
  return 0;
}
