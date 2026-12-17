// RUN: --memory-model tso --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);

int data, ready;

void *worker(void *arg) {
  data = 42;
  ready = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  if (ready && data != 42) reach_error();
  pthread_join(t, 0);
  if (!ready) reach_error();
}
