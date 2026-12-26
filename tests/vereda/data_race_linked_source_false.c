// The source of memcpy races with the parent write.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <string.h>
static char data[48];
static void *worker(void *p) {
  memcpy(data + 16, data, 8);
  memmove(data + 20, data + 16, 8);
  memset(data + 28, 42, 4);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  data[0] = 1;
  pthread_join(t, 0);
  return data[0];
}
