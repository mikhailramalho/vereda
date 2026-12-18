// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: threaded memtrack requires suspended roots$
#include <pthread.h>
#include <stdlib.h>

// The worker can overwrite its last pointer before waiting indefinitely.
// No root from an earlier suspension may justify this prefix.
pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *arg) {
  void *volatile saved = malloc(8);
  saved = 0;
  pthread_mutex_lock(&gate);
  pthread_mutex_unlock(&gate);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_mutex_lock(&gate);
  pthread_create(&t, 0, worker, 0);
  return 0;
}
