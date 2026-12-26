// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// An address inside a named mutex cannot identify another lock.
#include <pthread.h>
static pthread_mutex_t locks[2];
int main(void) {
  pthread_mutex_t *p = (pthread_mutex_t *)((unsigned char *)&locks[0] + 1);
  pthread_mutex_init(p, 0);
  pthread_mutex_lock(p);
  pthread_mutex_unlock(p);
}
