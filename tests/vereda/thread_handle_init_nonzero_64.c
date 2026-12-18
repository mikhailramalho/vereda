// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: invalid pthread handle storage
#include <pthread.h>
#include "../concurrency_native.h"
static pthread_t handle = 1;
static void *worker(void *arg) { return 0; }
int main(void) {
#ifndef VEREDA_NATIVE
  // Joining an invented pthread_t is undefined in POSIX; no native replay.
  pthread_join(handle, 0);
#endif
  pthread_create(&handle, 0, worker, 0);
  pthread_join(handle, 0);
  return 0;
}
