// RUN: --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A worker returns the result of its own join, once a small integer and once
// the address of an object, and main reads both results as integers.
#include <pthread.h>
#include "../concurrency_native.h"
#define check(c) do { if (!(c)) reach_error(); } while (0)
int cell[2];
void *leaf(void *a) { return a; }
void *relay(void *a) {
  pthread_t t;
  void *r;
  if (pthread_create(&t, 0, leaf, a)) pthread_exit(a);
  pthread_join(t, &r);
  return r;
}
int main(void) {
  pthread_t t, u;
  void *r, *q;
  if (pthread_create(&t, 0, relay, (void *)7L)) return 0;
  pthread_join(t, &r);
  if (pthread_create(&u, 0, relay, &cell[1])) return 0;
  pthread_join(u, &q);
  check((long)r == 7);
  check((long)q - (long)cell == sizeof(int));
  return 0;
}
