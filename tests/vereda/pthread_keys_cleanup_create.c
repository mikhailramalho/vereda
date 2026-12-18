// EXPECT: ^VERIFICATION SUCCESSFUL$
// Growing the table in the first callback must leave the other key intact.
#include <assert.h>
#include <pthread.h>

static pthread_key_t a, b;
static int first, second, calls;

static void cleanup(void *p) {
  pthread_key_t extra;
  assert(pthread_key_create(&extra, 0) == 0);
  assert(pthread_getspecific(extra) == 0);
  assert(pthread_setspecific(extra, p) == 0);
  assert(pthread_getspecific(extra) == p);
  ++calls;
}

static void *worker(void *arg) {
  pthread_setspecific(a, &first);
  pthread_setspecific(b, &second);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_key_create(&a, cleanup);
  pthread_key_create(&b, cleanup);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(calls == 2);
}
