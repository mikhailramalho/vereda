// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// C11 has no static initializer for this type: zero bytes are not enough.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static mtx_t m;
static int done;
static int worker(void *arg) {
  mtx_lock(&m);
  mtx_unlock(&m);
  done = 1;
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (!done) reach_error();
  return 0;
}
