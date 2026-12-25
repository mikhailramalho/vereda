// EXPECT: ^VERIFICATION FAILED$
// The number of a thread is not known.
#include <assert.h>
#include <pthread.h>
int main(void) {
  assert(pthread_self() != 5);
  return 0;
}
