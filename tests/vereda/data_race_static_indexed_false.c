// Racy twin of data_race_static_indexed_safe.c: one worker accesses the
// indexed array through a pointer argument without holding the mutex (#15).
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>

static unsigned buf[4];
static pthread_mutex_t m;

static void *w1(void *arg) {
  unsigned *p = (unsigned *)arg;
  pthread_mutex_lock(&m);
  p[0] = 1;
  pthread_mutex_unlock(&m);
  return 0;
}

static void *w2(void *arg) {
  unsigned *p = (unsigned *)arg;
  p[0] = 2;
  return 0;
}

int main(void) {
  pthread_t t1, t2;
  pthread_mutex_init(&m, 0);
  pthread_create(&t1, 0, w1, buf);
  pthread_create(&t2, 0, w2, buf);
  pthread_join(t1, 0);
  pthread_join(t2, 0);
  return 0;
}
