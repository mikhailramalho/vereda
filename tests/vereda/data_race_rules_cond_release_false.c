// The wait releases the mutex, so the other thread sees the flag set.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int x, inside;
void *a(void *arg) {
  pthread_mutex_lock(&m);
  inside = 1;
  pthread_cond_wait(&c, &m);
  x++;
  inside = 0;
  pthread_mutex_unlock(&m);
  return 0;
}
void *b(void *arg) {
  pthread_mutex_lock(&m);
  int seen = inside;
  pthread_cond_broadcast(&c);
  pthread_mutex_unlock(&m);
  if (seen) x++;
  return 0;
}
int main(void) {
  pthread_t t, u;
  pthread_create(&t, 0, a, 0);
  pthread_create(&u, 0, b, 0);
  pthread_join(u, 0);
  return 0;
}
