// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT: data race with main
#include <pthread.h>

int x, y, z;

void *w(void *a) {
  volatile int l = y;
  l = l * 3 + 1;
  x = l;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, w, 0);
  volatile int m = z;
  m = m * 5 + 1;
  x = m;
  pthread_join(t, 0);
}
