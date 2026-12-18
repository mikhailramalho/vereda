// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A similarly named user type must not shrink the library mutex extent.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
typedef struct { char c[8]; } my_pthread_mutex_t;
my_pthread_mutex_t fake;
int value;
#define AT(i) ((void *)(base + (i) * sizeof(pthread_mutex_t)))
static void *worker(void *arg) {
  char *base = arg;
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  pthread_mutex_lock(AT(i));
  int v = value; value = v + 1;
  pthread_mutex_unlock(AT(i));
  return 0;
}
int main(void) {
  char *base = malloc(sizeof(pthread_mutex_t) + 8);
  __VERIFIER_assume(base != 0);
  pthread_mutex_init(AT(0), 0);
  pthread_mutex_init(AT(1), 0);
  pthread_t t;
  pthread_create(&t, 0, worker, base);
  pthread_mutex_lock(AT(0)); pthread_mutex_lock(AT(1));
  int v = value; value = v + 1;
  pthread_mutex_unlock(AT(1)); pthread_mutex_unlock(AT(0));
  pthread_join(t, 0);
  pthread_mutex_destroy(AT(0)); pthread_mutex_destroy(AT(1)); free(base);
  if (value != 2) return 1;
  return 0;
}
