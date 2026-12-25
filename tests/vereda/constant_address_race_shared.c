// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The memory at a constant address is no object, but two threads share it.
#include <pthread.h>
static void *worker(void *arg) {
  (void)arg;
  *(int *)8 = 1;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  *(int *)8 = 2;
  pthread_join(t, 0);
  return 0;
}
