// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <pthread.h>

extern void reach_error(void);
static pthread_key_t plain, active;
static int x, y;

static void cleanup(void *arg) {
  void *before = pthread_getspecific(plain);
  if (pthread_getspecific(plain) != before) reach_error();
  pthread_setspecific(plain, arg);
  if (pthread_getspecific(plain) != arg) reach_error();
}

static void *worker(void *arg) {
  pthread_key_create(&plain, 0);
  pthread_key_create(&active, cleanup);
  pthread_setspecific(plain, &x);
  pthread_setspecific(active, &y);
  pthread_exit(0);
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
