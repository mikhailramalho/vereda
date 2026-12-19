// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check proved every shared access pair safe
#include <pthread.h>
pthread_mutex_t m1 = PTHREAD_MUTEX_INITIALIZER, m2 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t *a = &m1, *b = &m2;
pthread_mutex_t *mp = &m1;
int x;
void *w(void *arg) { pthread_mutex_lock(mp); x = 1; pthread_mutex_unlock(mp); return 0; }
int main(void) {
  pthread_t t;
  *(long *)&mp = *(long *)&b;
  pthread_create(&t, 0, w, 0);
  pthread_mutex_lock(&m1); x = 2; pthread_mutex_unlock(&m1);
  pthread_join(t, 0);
  return 0;
}
