// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Checking bound k = 2
#include "../thread_result_native.h"
int x = 1, y = 1;
void *worker(void *p) { __VERIFIER_atomic_begin(); x = (y+1)%4; __VERIFIER_atomic_end(); return 0; }
int main(void) {
  pthread_t id; void *result;
  pthread_create(&id, 0, worker, 0);
  pthread_join(id, &result);
  __VERIFIER_atomic_begin();
  if (x == y) reach_error();
  __VERIFIER_atomic_end();
  return 0;
}
