// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
#include "thread_pointer_copy.h"

static void *worker(void *p) {
  if (*(volatile unsigned char *)&slots[1]) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  publish();
  pthread_create(&t, 0, worker, 0);
  slots[1] = &y;
  pthread_join(t, 0);
}
