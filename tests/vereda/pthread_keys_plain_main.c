// RUN: -m32 --deadlock-check
// RUN: -m64 --deadlock-check
// EXPECT: FAILED +\[reach_error.assertion.1\]
// EXPECT: ^VERIFICATION FAILED$
// Engage the SC walker even in a program with no pthread_create.
#include <assert.h>
#include <pthread.h>

static pthread_key_t plain, active;
static int x, y;

void reach_error(void) { assert(0); }

static void cleanup(void *arg) {
  if (pthread_getspecific(plain) != &x) reach_error();
}

int main(void) {
  pthread_key_create(&plain, 0);
  pthread_key_create(&active, cleanup);
  pthread_setspecific(plain, &x);
  pthread_setspecific(active, &y);
  pthread_exit(0);
}
