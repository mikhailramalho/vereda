// RUN: -m32 --ub-float-cast-overflow-check
// RUN: -m64 --ub-float-cast-overflow-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: floating-point conversion out of range of signedbv on typecast
// Twin of thread_float_cast_safe.c: the product can pass the range of int.
#include <pthread.h>

extern float __VERIFIER_nondet_float(void);
int shared;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *arg) {
  float f = __VERIFIER_nondet_float();
  if (f > 0.0f && f < 1e9f) {
    pthread_mutex_lock(&m);
    shared = (int)(f * 1000.0f);
    pthread_mutex_unlock(&m);
  }
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&m);
  shared = 1;
  pthread_mutex_unlock(&m);
  pthread_join(t, 0);
  return 0;
}
