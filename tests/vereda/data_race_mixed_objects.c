// RUN: -m32 --ub-data-race-check --multi-property --unwind 1
// RUN: -m64 --ub-data-race-check --multi-property --unwind 1
// EXPECT: FAILED\s+\[worker.data-race.1\]\s+line 100\s+data race with main at .*:200$
// EXPECT: FAILED\s+\[worker.data-race.2\]\s+line 100\s+data race with main at .*:202$
// EXPECT: FAILED\s+\[worker.data-race.3\]\s+line 102\s+data race with main at .*:200$
// EXPECT: FAILED\s+\[worker.data-race.4\]\s+line 102\s+data race with main at .*:203$
// EXPECT-NOT: worker.data-race.5
// EXPECT: ^VERIFICATION FAILED$
// The earlier symbolic write can alias both later writes. Keep it before
// the direct writes in the property list and ignore the disjoint spare.
#include <pthread.h>
extern int __VERIFIER_nondet_int(void);
int x, y, z, spare;
void *worker(void *arg) {
#line 100
  y = 1;
  int *q = __VERIFIER_nondet_int() ? &x : &z;
  *q = 2;
  return 0;
}
int main(void) {
  pthread_t id;
  pthread_create(&id, 0, worker, 0);
  int *p = __VERIFIER_nondet_int() ? &y : &z;
#line 200
  *p = 3;
  spare = 4;
  y = 5;
  x = 6;
  pthread_join(id, 0);
}
