// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed thrd_create starts no thread and returns one of two values.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
#include <sys/resource.h>
static void reach_error(void) { _Exit(42); }
// No address space is left for the stack of a thread.
static void exhaust(void) { setrlimit(RLIMIT_AS, &(struct rlimit){1 << 20, 1 << 20}); }
#else
extern void reach_error(void);
static void exhaust(void) {}
#endif
static int ran;
static int worker(void *arg) { ran = 1; return 0; }
int main(void) {
  thrd_t t;
  exhaust();
  int result = thrd_create(&t, worker, 0);
  if (result == thrd_success) {
    thrd_join(t, 0);
    if (!ran) reach_error();
  } else if (ran || (result != thrd_nomem && result != thrd_error)) {
    reach_error();
  }
  return 0;
}
