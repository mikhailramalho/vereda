// RUN: --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// A result given to pthread_exit or returned is read as an integer while a
// detached thread runs the same function.
#include <pthread.h>
#include "../concurrency_native.h"
#define check(c) do { if (!(c)) reach_error(); } while (0)
int cell;
void *quit(void *a) { if (a) pthread_exit(&cell); return (void *)2L; }
int main(void) {
  pthread_t t, d;
  void *r;
  int i = __VERIFIER_nondet_int();
  if (pthread_create(&d, 0, quit, (void *)4L)) return 0;
  pthread_detach(d);
  if (pthread_create(&t, 0, quit, (void *)(long)(i != 0))) return 0;
  pthread_join(t, &r);
  check(i ? (int *)(long)r == &cell + 1 : (long)r == 2);
  return 0;
}
