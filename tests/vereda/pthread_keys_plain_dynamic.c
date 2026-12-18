// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>

extern void reach_error(void);
static pthread_key_t plain, active;
static int x, y;

static int calls;

static void cleanup(void *arg) {
  if (++calls == 1) {
    pthread_setspecific(active, arg);
  } else if (pthread_getspecific(plain) == 0) {
    reach_error();
  }
}

static void (*volatile selected)(void *);

static void *worker(void *arg) {
  pthread_key_create(&active, cleanup);
  pthread_key_create(&plain, selected);
  pthread_setspecific(plain, &x);
  pthread_setspecific(active, &y);
  pthread_exit(0);
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
