// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return arg; }
int main(void) {
  int *a = malloc(2 * sizeof *a);
  if (!a) return 0;
  a[0] = 3;
  a[1] = 5;
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  a[i] = 17;
  int v = a[i];
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
#ifdef VEREDA_NATIVE
  free(a);
#endif
  if (v == 17) reach_error();
}
