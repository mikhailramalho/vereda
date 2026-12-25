// RUN: --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The result names a block the worker allocated, which main reaches again
// through an integer.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
#define check(c) do { if (!(c)) reach_error(); } while (0)
void *worker(void *a) {
  int *p = malloc(2 * sizeof *p);
  if (!p) return 0;
  p[0] = 1;
  p[1] = 2;
  return p;
}
int main(void) {
  pthread_t t;
  void *r;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  pthread_join(t, &r);
  if (r) {
    int *p = (int *)((long)r + sizeof(int));
    check(*p == 2);
  }
  free(r);
  return 0;
}
