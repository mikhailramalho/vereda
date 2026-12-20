// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Thread-modular sequential induction proves every thread
#include <pthread.h>
static int shared;
static int limit;
static void *worker(void *arg) {
  for (int i = 0; i < limit; ++i) {
    int x = shared;
    if (x >= 0 && x < 100) shared = x + 1;
  }
  return 0;
}
int main(void) {
  limit = 4;
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}
