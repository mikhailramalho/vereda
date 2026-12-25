// RUN: --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A thread writes the next start routine and returns its address, which main
// reads through an integer.
#include <pthread.h>
#include "../concurrency_native.h"
#define check(c) do { if (!(c)) reach_error(); } while (0)
void *one(void *a) { return (void *)1L; }
void *entry(void *a) { return a; }
void *(*slot)(void *) = one;
void *filler(void *a) {
  slot = entry;
  return (void *)entry;
}
int main(void) {
  pthread_t t, u;
  void *r, *q;
  if (pthread_create(&t, 0, filler, 0)) return 0;
  pthread_join(t, &r);
  check((void *(*)(void *))(long)r == entry);
  if (pthread_create(&u, 0, slot, (void *)3L)) return 0;
  pthread_join(u, &q);
  check((long)q == 3);
  return 0;
}
