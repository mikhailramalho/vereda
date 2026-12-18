// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
#include "../concurrency_native.h"

static _Atomic int count;
static void *worker(void *arg) {
  // Prefix stores must remain visible through the SC ledger in the child.
  if (*(int *)arg != 17) reach_error();
  return 0;
}
int main(void) {
  int *a = malloc(2 * sizeof *a);
  if (!a) return 0;
  a[0] = 3;
  a[1] = 5;
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  a[i] = 17;
  int v = a[i];
  // A shared RMW ends shadow forwarding before subsequent observations.
  int old = atomic_fetch_add(&count, 1);
  int updated = atomic_load(&count);
  pthread_t t;
  pthread_create(&t, 0, worker, a + i);
  pthread_join(t, 0);
#ifdef VEREDA_NATIVE
  free(a);
#endif
  if (v != 17 || updated != old + 1) reach_error();
}
