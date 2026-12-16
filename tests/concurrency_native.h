// Native replay only: finish each real child before returning from create.
// The mutex handshake forces the documented schedules without a C data race.
#pragma once
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static void native_assume_stop(void);
static void __VERIFIER_assume(int b) { if (!b) native_assume_stop(); }
static int __VERIFIER_nondet_int(void) { return 1; }
static void __VERIFIER_atomic_begin(void) {}
static void __VERIFIER_atomic_end(void) {}
struct native_start {
  void *(*fn)(void *);
  void *arg;
  pthread_mutex_t mutex;
  pthread_cond_t cond;
  int done;
};
static _Thread_local struct native_start *native_current;
// Replay a false assume as the end of this thread's observed prefix. Tests
// with such a worker check their property before its unreachable join; native
// thread cleanup therefore cannot invent the observed assertion violation.
static void native_assume_stop(void) {
  struct native_start *s = native_current;
  if (!s) _Exit(0);
  pthread_exit(0);
}
static void native_complete(void *arg) {
  struct native_start *s = arg;
  native_current = 0;
  pthread_mutex_lock(&s->mutex);
  s->done = 1;
  pthread_cond_signal(&s->cond);
  pthread_mutex_unlock(&s->mutex);
}
static void *native_worker(void *arg) {
  struct native_start *s = arg;
  native_current = s;
  void *result;
  pthread_cleanup_push(native_complete, s);
  result = s->fn(s->arg);
  pthread_cleanup_pop(1);
  return result;
}
static int native_create(pthread_t *t, const pthread_attr_t *attr,
                         void *(*fn)(void *), void *arg) {
  struct native_start s = {fn, arg, PTHREAD_MUTEX_INITIALIZER,
                           PTHREAD_COND_INITIALIZER, 0};
  pthread_mutex_lock(&s.mutex);
  int result = pthread_create(t, attr, native_worker, &s);
  if (result) abort();
  while (!s.done) pthread_cond_wait(&s.cond, &s.mutex);
  pthread_mutex_unlock(&s.mutex);
  pthread_cond_destroy(&s.cond);
  pthread_mutex_destroy(&s.mutex);
  return result;
}
#define pthread_create native_create
#else
extern void reach_error(void);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
#endif
