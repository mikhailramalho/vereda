// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static int __VERIFIER_nondet_int(void) { return 0; }
#else
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#endif
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
#ifdef VEREDA_NATIVE
// Force an allowed spurious wait return using native atomic timed release
// and reacquisition. No application signal or predicate change occurs.
static int spurious(pthread_cond_t *c, pthread_mutex_t *m) {
  const struct timespec past={0,0};
  int r=pthread_cond_timedwait(c,m,&past);
  if (r!=0 && r!=ETIMEDOUT) _Exit(43);
  return 0;
}
#define pthread_cond_wait spurious
#endif
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_mutex_lock(&m); pthread_cond_wait(&c,&m); if (0) reach_error(); pthread_mutex_unlock(&m); pthread_join(t,0); }
