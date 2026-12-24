// A worker passes the joined slot to a thread that it never joins.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT-NOT: ^TRUE$
#include <pthread.h>
int x;
void *w1(void *a) { return 0; }
void *w2(void *a) { x = 1; return 0; }
void *w(void *q) {
  pthread_t a, b, t;
  pthread_create(&a, 0, w1, 0);
  t = a;
  pthread_create(&b, 0, w2, &t); /* &t is only the argument */
  pthread_join(t, 0);            /* joins w1, not w2 */
  return 0;
}
int main() {
  pthread_t c;
  pthread_create(&c, 0, w, 0);
  pthread_join(c, 0);
  x = 2;
  return 0;
}
