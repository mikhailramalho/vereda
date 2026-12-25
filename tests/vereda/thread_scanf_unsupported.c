// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: unmodelled threaded call .*scanf
// EXPECT: ^UNKNOWN$
// Unsupported conversions still reject the full call.
#include <pthread.h>
#include <stdio.h>
static float x;
static void *worker(void *arg) {
  scanf("%f", &x);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  x = 1;
  pthread_join(t, 0);
}
