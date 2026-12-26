// RUN: -m32 --property no-data-race
// RUN: -m64 --property no-data-race
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Protocol invariant excludes
#include <pthread.h>
pthread_mutex_t m;
void *worker(void *p) {
  pthread_mutex_init(&m, 0);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_init(&m, 0);
  pthread_join(t, 0);
}
