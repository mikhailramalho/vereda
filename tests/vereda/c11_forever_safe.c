// RUN: --property-file %S/properties/no-data-race.prp
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A worker without end keeps the count at zero whenever the mutex is free.
#include <threads.h>
extern void reach_error(void);
static mtx_t m;
static int x;
static int worker(void *arg) {
  for (;;) {
    mtx_lock(&m);
    ++x;
    --x;
    mtx_unlock(&m);
  }
  return 0;
}
int main(void) {
  thrd_t t;
  if (mtx_init(&m, mtx_plain) != thrd_success) return 0;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  mtx_lock(&m);
  if (x != 0) reach_error();
  mtx_unlock(&m);
  return 0;
}
