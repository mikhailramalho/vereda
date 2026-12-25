// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two threads share one flag: init runs once, before either call returns.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static once_flag flag = ONCE_FLAG_INIT;
static int calls;
static void init(void) { ++calls; }
static int worker(void *arg) {
  call_once(&flag, init);
  return calls;
}
int main(void) {
  thrd_t t;
  int r = 0;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  call_once(&flag, init);
  thrd_join(t, &r);
  if (calls != 1 || r != 1) reach_error();
  return 0;
}
