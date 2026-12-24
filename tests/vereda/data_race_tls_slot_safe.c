// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// Repeated instances each have a separate slot.
#include <pthread.h>
_Thread_local volatile int data;
static void *worker(void *arg) {
  ++data;
  return 0;
}
int main(void) {
  pthread_t t;
  for (int i = 0; i < 2; ++i)
    pthread_create(&t, 0, worker, 0);
}
