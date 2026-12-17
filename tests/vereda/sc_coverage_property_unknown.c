// RUN: --property-file %S/properties/no-overflow.prp
// RUN: --property-file %S/properties/termination.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: ^TRUE$
// No arithmetic remains, but the SC walk does not cover these properties.
#include <pthread.h>

static void *worker(void *arg) { return arg; }

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
