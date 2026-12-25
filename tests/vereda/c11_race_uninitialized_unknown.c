// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A lock of a mutex that may not have been initialised protects nothing.
#include <threads.h>
extern int __VERIFIER_nondet_int(void);
static mtx_t m;
static int counter;
static int worker(void *arg) {
  mtx_lock(&m);
  ++counter;
  mtx_unlock(&m);
  return 0;
}
int main(void) {
  thrd_t a, b;
  if (__VERIFIER_nondet_int()) mtx_init(&m, mtx_plain);
  if (thrd_create(&a, worker, 0) != thrd_success) return 0;
  if (thrd_create(&b, worker, 0) != thrd_success) return 0;
  thrd_join(a, 0);
  thrd_join(b, 0);
  return 0;
}
