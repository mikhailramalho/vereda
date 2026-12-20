// RUN: --k-induction --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
static int data[4];
static void *worker(void *arg) {
  data[0] = 1;
  volatile int value = data[4];
  return 0;
}
int main(void) {
  pthread_t a;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0);
  return 0;
}
