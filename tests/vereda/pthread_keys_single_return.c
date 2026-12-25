// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One thread: a key keeps its value, a new key has none, and no destructor
// runs when the process ends without pthread_exit.
#include <pthread.h>
#include <stdlib.h>
#ifdef VEREDA_NATIVE
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int freed;
static void drop(void *p) { freed = 1; }
static void check(void) {
  if (freed) reach_error();
}
int main(void) {
  pthread_key_t a, b;
  int x = 1, y = 2;
  atexit(check);
  if (pthread_key_create(&a, drop) || pthread_key_create(&b, 0)) return 0;
  if (pthread_getspecific(a)) reach_error();
  if (pthread_setspecific(a, &x) || pthread_setspecific(b, &y)) return 0;
  if (a == b || *(int *)pthread_getspecific(a) + 1 != *(int *)pthread_getspecific(b)) reach_error();
  pthread_key_delete(b);
  if (pthread_key_create(&b, 0)) return 0;
  if (pthread_getspecific(b)) reach_error();
  return 0;
}
