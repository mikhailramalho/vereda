// RUN: --memory-model tso --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
extern void reach_error(void);

int x, y, result;

void *worker(void *arg) {
  x = 1;
  __atomic_thread_fence(__ATOMIC_ACQUIRE);
  result = y;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  y = 1;
  __atomic_thread_fence(__ATOMIC_ACQUIRE);
  int r = x;
  pthread_join(t, 0);
  if (!r && !result) reach_error();
}
