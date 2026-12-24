// The joined slot is the argument of the second thread, not its handle.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT-NOT: ^TRUE$
#include <pthread.h>
int x;
void *w1(void *a) { return 0; }
void *w2(void *a) { x = 1; return 0; }
int main() {
  pthread_t a, b, t;
  pthread_create(&a, 0, w1, 0);
  t = a;
  pthread_create(&b, 0, w2, &t);
  pthread_join(t, 0);
  x = 2;
  return 0;
}
