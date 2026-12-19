// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
extern void reach_error(void);

// The flags are never both false. The worker must run between the two
// loads for this loop to exit. Keep those loads independently schedulable.
atomic_bool a, b = true;
void *writer(void *arg) {
  atomic_store(&a, true);
  atomic_store(&b, false);
  return 0;
}
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, writer, 0);
  while (atomic_load(&a) || atomic_load(&b)) { }
  reach_error();
  pthread_join(thread, 0);
  return 0;
}
