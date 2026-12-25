// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// thrd_join stores the int, sign included, that the thread returned or gave
// to thrd_exit.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int returned(void *arg) { return *(int *)arg - 10; }
static int exited(void *arg) { thrd_exit(-7); }
int main(void) {
  thrd_t a, b;
  static int three = 3;
  int x = 0, y = 0;
  if (thrd_create(&a, returned, &three) != thrd_success) return 0;
  if (thrd_create(&b, exited, 0) != thrd_success) return 0;
  if (thrd_join(a, &x) != thrd_success || thrd_join(b, &y) != thrd_success) reach_error();
  if (x != -7 || y != -7) reach_error();
  return 0;
}
