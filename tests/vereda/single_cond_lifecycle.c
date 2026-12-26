// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A condition with no waiters needs no mutex, for either initialization style.
#include <pthread.h>
extern void reach_error(void);
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_cond_t dynamic;
int main(void) {
  if (pthread_cond_signal(&cv)) reach_error();
  if (pthread_cond_destroy(&cv)) return 0;
  if (pthread_cond_init(&dynamic, 0)) return 0;
  if (pthread_cond_broadcast(&dynamic)) reach_error();
  pthread_cond_destroy(&dynamic);
}
