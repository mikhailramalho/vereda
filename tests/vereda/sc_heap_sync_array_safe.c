// RUN: --unwind 3 -m32 --property-file %S/properties/unreach-call.prp
// RUN: --unwind 3 -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
static int value;
static void *worker(void *arg) {
  pthread_mutex_t *locks = arg;
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  pthread_mutex_lock(&locks[i]);
  value = 7;
  pthread_mutex_unlock(&locks[i]);
  return 0;
}
int main(void) {
  pthread_mutex_t *locks = malloc(2 * sizeof(*locks));
  pthread_cond_t *condition = malloc(sizeof(*condition));
  __VERIFIER_assume(locks != 0 && condition != 0);
  for (int i = 0; i < 2; ++i) pthread_mutex_init(&locks[i], 0);
  pthread_cond_init(condition, 0);
  pthread_t t;
  pthread_create(&t, 0, worker, locks);
  pthread_join(t, 0);
  if (value != 7) reach_error();
  for (int i = 0; i < 2; ++i) pthread_mutex_destroy(&locks[i]);
  pthread_cond_signal(condition);
#ifdef VEREDA_NATIVE
  pthread_cond_destroy(condition);
  free(locks);
  free(condition);
#endif
}
