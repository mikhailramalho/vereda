// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static int x, y;
static int *source = &x;
static unsigned char saved[sizeof source];

static void publish(int **slot) {
  *slot = &y;
}

static void *worker(void *arg) {
  // The snapshot must include the aliasing write, in memory order.
  for (unsigned i = 0; i < sizeof source; ++i)
    if (saved[i] != ((unsigned char *)&source)[i]) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  publish(&source);
  for (unsigned i = 0; i < sizeof source; ++i)
    saved[i] = ((unsigned char *)&source)[i];
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
