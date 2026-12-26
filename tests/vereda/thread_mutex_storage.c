// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A nonzero initializer in adjacent storage must not prevent explicit
// initialization of a mutex identified by an array index and field offset.
#include <pthread.h>
extern void reach_error(void);

struct slot { long long marker; pthread_mutex_t locks[2]; };
static struct slot slots[2] = { [1].marker = 41 };

static void *worker(void *arg) {
  pthread_mutex_lock(&slots[1].locks[1]);
  ++slots[1].marker;
  pthread_mutex_unlock(&slots[1].locks[1]);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_mutex_init(&slots[1].locks[1], 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (slots[1].marker != 42) reach_error();
}
