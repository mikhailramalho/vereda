// A program-defined memset can write memory other than its destination.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stddef.h>
static int x;

void *memset(void *dst, int value, size_t n) {
  x = value;
  return dst;
}
static void *worker(void *arg) {
  char tmp;
  memset(&tmp, 1, 1);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  x += 2;
  pthread_join(t, 0);
  return x;
}
