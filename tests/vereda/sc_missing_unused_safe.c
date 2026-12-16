// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Checking bound k = 2
#include "../thread_result_native.h"
int x = 1, y = 1;
// Falling off the worker is permitted when its result is never used.
void *worker(void *p) { x = 2; }
int main(void) {
  pthread_t id; void *result;
  pthread_create(&id, 0, worker, 0);
  pthread_join(id, &result);
  if (x == y) reach_error();
  return 0;
}
