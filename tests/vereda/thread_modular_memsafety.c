// RUN: --k-induction --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Thread-modular sequential induction proves every thread
#include <pthread.h>
static int data[4];
static int limit;
static void *worker(void *arg) {
  for (int i = 0; i < limit; ++i) data[i] = i;
  return 0;
}
int main(void) {
  limit = 4;
  pthread_t a;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0);
  return 0;
}
