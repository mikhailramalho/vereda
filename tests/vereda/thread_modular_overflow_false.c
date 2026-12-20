// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static int shared = INT_MAX;
static void *worker(void *arg) {
  shared = shared + 1;
  return 0;
}
int main(void) {
  pthread_t a;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0);
  return 0;
}
