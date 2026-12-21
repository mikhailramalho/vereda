// RUN: -m32 --force-malloc-success --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --force-malloc-success --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
// Leak roots are observed outside the ordinary SC memory reads.
#include <stdlib.h>
#include "thread_pointer_copy.h"

static void *worker(void *p) {
  if (slots[0] != &x || slots[1] != &y) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  void *keep = malloc(8);
  publish();
  slots[1] = &y;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  free(keep);
}
