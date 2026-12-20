// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Thread-modular sequential induction proves every thread
#include <pthread.h>
static int shared;
static void *worker(void *arg) {
  shared = 1;
  shared = shared + 1;
  return 0;
}
int main(void) {
  pthread_t a;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0);
  return 0;
}
