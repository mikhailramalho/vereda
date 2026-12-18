// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The worker publishes the callback before arriving. With two participants
// main can leave the barrier and must see that callback in the stack record.
#include <pthread.h>
#include <stdio.h>

#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif

struct record {
  pthread_mutex_t lock;
  void (*callback)(void);
};
pthread_barrier_t ready;

static void report(void) {
  puts("ready");
  reach_error();
}

static void *worker(void *arg) {
  struct record *r = arg;
  pthread_mutex_lock(&r->lock);
  r->callback = report;
  pthread_mutex_unlock(&r->lock);
  pthread_barrier_wait(&ready);
  return 0;
}

int main(void) {
  unsigned count;
#ifdef VEREDA_NATIVE
  ungetc('2', stdin);
#endif
  if (scanf("%u", &count) != 1 || count < 2 || count > 3) return 0;
  struct record r;
  pthread_mutex_init(&r.lock, 0);
  r.callback = 0;
  pthread_barrier_init(&ready, 0, count);
  pthread_t t;
  pthread_create(&t, 0, worker, &r);
  pthread_barrier_wait(&ready);
  pthread_mutex_lock(&r.lock);
  r.callback();
  pthread_mutex_unlock(&r.lock);
  pthread_join(t, 0);
  return 0;
}
