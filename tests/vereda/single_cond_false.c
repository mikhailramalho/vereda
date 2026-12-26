// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
extern void reach_error(void);
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
int main(void) {
  if (!pthread_cond_broadcast(&cv)) reach_error();
}
