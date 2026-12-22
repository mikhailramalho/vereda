// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Main initializes the mutex fields before it starts the workers, so each
// worker inherits the initialization. Without that, proving every lock
// initialized took a solver search over all interleavings during the walk,
// and its time grew exponentially with the number of workers.
#include <pthread.h>
#include "../concurrency_native.h"
#define N 4
struct entry { int refs; pthread_mutex_t m; } cache[2];
void *worker(void *arg) {
  for (int i = 0; i < 2; i++) {
    pthread_mutex_lock(&cache[i].m);
    cache[i].refs++;
    if (cache[i].refs > N) reach_error();
    pthread_mutex_unlock(&cache[i].m);
  }
  return 0;
}
int main(void) {
  for (int i = 0; i < 2; i++) pthread_mutex_init(&cache[i].m, 0);
  pthread_t t[N];
  for (int i = 0; i < N; i++) pthread_create(&t[i], 0, worker, 0);
  for (int i = 0; i < N; i++) pthread_join(t[i], 0);
  if (cache[0].refs != N) reach_error();
  return 0;
}
