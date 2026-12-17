// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both orders are permitted. The other key stays set until its own turn.
#include <assert.h>
#include <pthread.h>

static pthread_key_t a, b;
static int first, second, order;

static void cleanup(void *value) {
  pthread_key_t other = value == &first ? b : a;
  assert((pthread_getspecific(other) == 0) == (order != 0));
  order = 10 * order + (value == &first ? 1 : 2);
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
  assert(order == 12 || order == 21);
  return 0;
}
