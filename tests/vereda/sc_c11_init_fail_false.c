// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// mtx_init and cnd_init may fail, in a program with threads too. glibc never does
// this, but C11 (7.26.3.3, 7.26.4.2) allows it.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
// The native replay forces the failures.
#define mtx_init(m, type) thrd_error
#define cnd_init(c) thrd_nomem
#else
extern void reach_error(void);
#endif
static int ran;
static int worker(void *arg) { ran = 1; return 0; }
static mtx_t m;
static cnd_t c;
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (mtx_init(&m, mtx_plain) == thrd_error && cnd_init(&c) == thrd_nomem) reach_error();
  return 0;
}
