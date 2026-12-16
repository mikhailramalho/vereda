// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED
// EXPECT-NOT: Checking bound k = 2
#include "../thread_result_native.h"
int x = 1, y = 1;
// Native replay takes the defined arm. The other arm has no result.
void *worker(void *p) { x = 2; if (__VERIFIER_nondet_int()) { reach_error(); return 0; } }
int main(void) {
  pthread_t id; void *result;
  pthread_create(&id, 0, worker, 0);
  // The worker fails on a defined path, before any missing result is used.
  pthread_join(id, &result);
  if (x == y) reach_error();
  if (result != 0) reach_error();
  return 0;
}
