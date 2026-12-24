// The parent reads before it creates its child, but another parent's child writes.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x, y;
void *child(void *arg) {
  pthread_mutex_lock(&m);
  x++;
  pthread_mutex_unlock(&m);
  return 0;
}
void *w(void *arg) {
  pthread_t v;
  int seen = x;
  pthread_create(&v, 0, child, 0);
  pthread_join(v, 0);
  if (seen > 5) return arg;
  return 0;
}
int main(void) {
  pthread_t t[2];
  for (int i = 0; i < 2; i++) pthread_create(&t[i], 0, w, 0);
  pthread_join(t[0], 0);
  pthread_join(t[1], 0);
  return 0;
}
