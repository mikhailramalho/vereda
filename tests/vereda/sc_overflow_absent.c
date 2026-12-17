// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: No overflow check in threaded input or prepared IR
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
#include <pthread.h>

static void *worker(void *arg) { return arg; }

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
