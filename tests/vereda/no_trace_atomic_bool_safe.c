// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "../concurrency_native.h"

atomic_bool a, b;
void *writer(void *arg) {
  atomic_store(&a, true);
  atomic_store(&b, true);
  return 0;
}
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, writer, 0);
  while (!atomic_load(&a) || !atomic_load(&b)) { }
  if (!atomic_load(&a) || !atomic_load(&b)) reach_error();
  pthread_join(thread, 0);
  return 0;
}
