// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// A successful second conversion can conflict with an ordinary write.
#include <pthread.h>
#include <stdio.h>
static int shared;
static void *worker(void *arg) {
  shared = 1;
  return 0;
}
int main(void) {
  pthread_t t;
  int local;
  pthread_create(&t, 0, worker, 0);
  scanf("%d %9d", &local, &shared);
  pthread_join(t, 0);
}
