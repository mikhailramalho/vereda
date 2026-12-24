// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include "sc_posix_review.h"

struct Arg { int index; };
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *arg) {
  struct Arg *a = arg;
  pthread_mutex_lock(&lock);
  A(a->index == 1);
  pthread_mutex_unlock(&lock);
  return 0;
}

int main(void) {
  pthread_t thread;
  struct Arg a;
  a.index = 1;
  pthread_mutex_lock(&lock);
  pthread_create(&thread, 0, worker, &a);
  a.index = 2;
  pthread_mutex_unlock(&lock);
  pthread_join(thread, 0);
}
