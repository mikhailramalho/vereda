// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// The stream lock does not protect a shared destination.
#include <pthread.h>
#include <stdio.h>
static int shared;
static void *worker(void *arg) {
  scanf("%d", &shared);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  scanf("%d", &shared);
  pthread_join(t, 0);
}
