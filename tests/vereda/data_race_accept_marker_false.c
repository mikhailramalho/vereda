// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check
#include <pthread.h>
int *p;
static void *worker(void *arg) {
  (void)arg;
  p[0] = 1;
  return 0;
}
int main(void) {
  int data[8];
  pthread_t ids[2];
  data[0] = 0;
  p = data;
  pthread_create(&ids[0], 0, worker, 0);
  data[0] = 2;
  pthread_join(ids[0], 0);
  return 0;
}
