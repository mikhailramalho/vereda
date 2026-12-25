// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// The handle is not set when thrd_create fails, so the join is undefined.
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
  thrd_create(&t, worker, 0);
  thrd_join(t, 0);
  return 0;
}
