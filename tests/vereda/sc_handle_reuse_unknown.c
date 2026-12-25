// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// The C library gives the second thread the handle of the first, which has been
// joined. Natively this reaches the error.
// NATIVE: UNDEFINED, the handle is used after its thread's lifetime
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static pthread_t old;
static int same;
static void *first(void *arg) { return 0; }
static void *second(void *arg) {
  if (pthread_self() == old) same = 1;
  return 0;
}
int main(void) {
  pthread_t t;
  if (pthread_create(&old, 0, first, 0)) return 0;
  pthread_join(old, 0);
  if (pthread_create(&t, 0, second, 0)) return 0;
  pthread_join(t, 0);
  if (same) reach_error();
  return 0;
}
