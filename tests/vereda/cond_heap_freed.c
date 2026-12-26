// A condition variable must not be used after its heap block is freed.
// RUN: --property valid-memsafety --k-induction
// EXPECT: ^VERIFICATION UNKNOWN.*storage is not live
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

int main(void) {
  pthread_cond_t *c = malloc(sizeof *c);
  if (!c)
    return 0;
  pthread_mutex_lock(&m);
  pthread_cond_init(c, 0);
  free(c);
  switch (__VERIFIER_nondet_int()) {
  case 0:
    pthread_cond_signal(c);
    break;
  case 1:
    pthread_cond_destroy(c);
    break;
  }
  pthread_mutex_unlock(&m);
}
