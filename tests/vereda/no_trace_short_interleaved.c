// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdatomic.h>
extern void reach_error(void);

// The flags are never both zero. The worker must run between the two
// loads for this loop to exit. Keep those loads independently schedulable.
atomic_int a, b = 1;
void *writer(void *arg) {
  atomic_store(&a, 1);
  atomic_store(&b, 0);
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
