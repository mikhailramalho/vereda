// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION FAILED$
#include "thread_pointer_copy.h"

static void *worker(void *p) {
  slots[1] = &y;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  publish();
  pthread_join(t, 0);
}
