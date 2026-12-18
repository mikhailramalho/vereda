// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdio.h>

char buf[4];

static void *worker(void *arg) {
  buf[3] = 42;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  fwrite(buf, 2, 2, stdout);
  pthread_join(t, 0);
  return 0;
}
