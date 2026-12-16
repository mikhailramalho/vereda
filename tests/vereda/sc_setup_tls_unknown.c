// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// An unsupported TLS return must not become an invented assertion failure.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
void *worker(void *p) { return p; }
int main(void) {
  pthread_key_t key;
  int r = pthread_key_create(&key, 0);
  if (r != 0 && r != EAGAIN && r != ENOMEM) reach_error();
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
