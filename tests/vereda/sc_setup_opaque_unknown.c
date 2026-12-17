// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: raw mutex storage access$
// Native glibc initializes this byte to zero; its representation is opaque
// to the prefix walker and must never supply an invented violating value.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *p) { return p; }
int main(void) {
  pthread_mutex_t mutex;
  pthread_mutex_init(&mutex, 0);
  if (*(unsigned char *)&mutex != 0) reach_error();
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
