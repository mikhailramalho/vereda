// RUN: -m32 --ub-data-race-check --multi-property --unwind 33
// RUN: -m64 --ub-data-race-check --multi-property --unwind 33
// EXPECT: FAILED\s+\[worker.data-race.1\]\s+line 100\s+data race with main at .*:200$
// EXPECT: FAILED\s+\[worker.data-race.2\]\s+line 100\s+data race with main at .*:201$
// EXPECT: FAILED\s+\[worker.data-race.3\]\s+line 100\s+data race with main at .*:203$
// EXPECT: FAILED\s+\[worker.data-race.4\]\s+line 100\s+data race with main at .*:204$
// EXPECT-NOT: worker.data-race.5
// EXPECT: ^VERIFICATION FAILED$
// The worker spans a cell boundary on either array. Visit the earlier
// crossing store once, interleaving the symbolic offset in program order.
#include <pthread.h>
extern int __VERIFIER_nondet_int(void);
struct __attribute__((packed)) Word { unsigned value; };
volatile unsigned char bytes[128], other[128];
void *worker(void *arg) {
  volatile unsigned char *base = __VERIFIER_nondet_int() ? bytes : other;
#line 100
  ((volatile struct Word *)(base + 15))->value = 1;
  return 0;
}
int main(void) {
  pthread_t id;
  pthread_create(&id, 0, worker, 0);
#line 200
  bytes[18] = 1;
  ((volatile struct Word *)(bytes + 14))->value = 2;
  bytes[13] = 3;
  bytes[__VERIFIER_nondet_int() & 63] = 4;
  other[15] = 5;
  for (unsigned i = 32; i < 64; ++i)
    bytes[i] = 6;
  pthread_join(id, 0);
}
