// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>

extern void reach_error(void);
static pthread_key_t plain, active;
static int x, y;

static void cleanup(void *arg) {
  if (pthread_getspecific(plain) != &x) reach_error();
}

static void *publish(void *arg) {
  pthread_key_create(&plain, 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, publish, 0);
  pthread_join(t, 0);
  pthread_key_create(&active, cleanup);
  pthread_setspecific(plain, &x);
  pthread_setspecific(active, &y);
  pthread_exit(0);
}
