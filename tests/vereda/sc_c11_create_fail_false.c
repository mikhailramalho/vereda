// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// thrd_create may fail.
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
  if (thrd_create(&t, worker, 0) != thrd_success) reach_error();
  thrd_join(t, 0);
  return 0;
}
