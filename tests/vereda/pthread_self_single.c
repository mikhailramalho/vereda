// EXPECT: ^VERIFICATION SUCCESSFUL$
// The only thread has one nonzero identity.
#include <assert.h>
#include <pthread.h>
int main(void) {
  pthread_t me = pthread_self();
  assert(me != 0);
  assert(pthread_self() == me);
  return 0;
}
