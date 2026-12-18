// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

struct state {
  int count;
  pthread_mutex_t lock;
  pthread_cond_t changed;
};

static struct state *s;

static void *increment(void *arg) {
  pthread_mutex_lock(&s->lock);
  ++s->count;
  pthread_cond_signal(&s->changed);
  pthread_mutex_unlock(&s->lock);
  return 0;
}

int main(void) {
  struct state *allocated = malloc(sizeof *allocated);
  if (!allocated) return 0;
  s = allocated;
  s->count = 0;
  pthread_mutex_init(&s->lock, 0);
  pthread_cond_init(&s->changed, 0);
  pthread_t t;
  pthread_create(&t, 0, increment, 0);
  pthread_join(t, 0);
  pthread_mutex_destroy(&s->lock);
  if (s->count != 1) reach_error();
#ifdef VEREDA_NATIVE
  pthread_cond_destroy(&s->changed);
  free(s);
#endif
}
