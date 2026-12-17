// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>

int x = 1;

void *worker(void *arg) {
  x++;
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
}
