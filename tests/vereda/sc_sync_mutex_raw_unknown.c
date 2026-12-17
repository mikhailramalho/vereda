// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: raw mutex storage access
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>

typedef pthread_mutex_t lock_t;
static lock_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
  *(volatile unsigned char *)&lock = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
