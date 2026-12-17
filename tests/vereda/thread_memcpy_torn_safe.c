// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Under the mutex main sees either no byte copied or both.
#include <pthread.h>
#include <string.h>
#include "../concurrency_native.h"

char buf[2] = {'x', 'x'};
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
  pthread_mutex_lock(&m);
  memcpy(buf, "ab", 2);
  pthread_mutex_unlock(&m);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&m);
  char first = buf[0], second = buf[1];
  pthread_mutex_unlock(&m);
  if (first == 'a' && second == 'x') reach_error();
  pthread_join(t, 0);
}
