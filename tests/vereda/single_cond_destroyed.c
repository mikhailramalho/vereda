// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid synchronization
// NATIVE: UNDEFINED
#include <pthread.h>
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
int main(void) {
  if (!pthread_cond_destroy(&cv)) pthread_cond_signal(&cv);
}
