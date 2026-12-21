// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "thread_pointer_copy.h"

static void *worker(void *p) {
  if (slots[0] != &x || slots[1] != &y) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  publish();
  slots[1] = &y;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
