// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// mtx_init fails with thrd_error only (C11 7.26.4.2), and what was initialised
// works.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int ran;
static int worker(void *arg) { ran = 1; return 0; }
static mtx_t m;
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  int result = mtx_init(&m, mtx_plain);
  if (result == thrd_success) {
    if (mtx_lock(&m) != thrd_success || mtx_trylock(&m) != thrd_busy) reach_error();
    mtx_unlock(&m);
  } else if (result != thrd_error) {
    reach_error();
  }
  return 0;
}
