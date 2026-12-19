// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <stdatomic.h>
#include "../concurrency_native.h"

atomic_int flags;
void *writer(void *arg) {
  atomic_store(&flags, 1);
  return 0;
}
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, writer, 0);
  int flipped = 0;
  while ((atomic_load(&flags) & 1) == 0) { flipped ^= 1; }
  if (flipped) reach_error();
  pthread_join(thread, 0);
  return 0;
}
