// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Neither thread has been joined when the other starts, so the handles differ.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static pthread_t a;
static int same;
static void *first(void *arg) { return 0; }
static void *second(void *arg) {
  if (pthread_self() == a) same = 1;
  return 0;
}
int main(void) {
  pthread_t b;
  if (pthread_create(&a, 0, first, 0)) return 0;
  if (pthread_create(&b, 0, second, 0)) return 0;
  if (a == b) reach_error();
  pthread_join(a, 0);
  pthread_join(b, 0);
  if (same) reach_error();
  return 0;
}
