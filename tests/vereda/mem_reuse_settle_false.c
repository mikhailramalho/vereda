// RUN: -m32 -DFORM=1 --property no-overflow
// RUN: -m32 -DFORM=1 --property unreach-call
// RUN: -m32 -DFORM=1 --property valid-memsafety
// RUN: -m64 -DFORM=1 --property no-overflow
// RUN: -m64 -DFORM=1 --property unreach-call
// RUN: -m64 -DFORM=1 --property valid-memsafety
// RUN: -m32 -DFORM=2 --property no-overflow
// RUN: -m32 -DFORM=2 --property unreach-call
// RUN: -m32 -DFORM=2 --property valid-memsafety
// RUN: -m64 -DFORM=2 --property no-overflow
// RUN: -m64 -DFORM=2 --property unreach-call
// RUN: -m64 -DFORM=2 --property valid-memsafety
// RUN: -m32 -DFORM=3 --property no-overflow
// RUN: -m32 -DFORM=3 --property unreach-call
// RUN: -m32 -DFORM=3 --property valid-memsafety
// RUN: -m64 -DFORM=3 --property no-overflow
// RUN: -m64 -DFORM=3 --property unreach-call
// RUN: -m64 -DFORM=3 --property valid-memsafety
// RUN: -m32 -DFORM=4 --property no-overflow
// RUN: -m32 -DFORM=4 --property unreach-call
// RUN: -m32 -DFORM=4 --property valid-memsafety
// RUN: -m64 -DFORM=4 --property no-overflow
// RUN: -m64 -DFORM=4 --property unreach-call
// RUN: -m64 -DFORM=4 --property valid-memsafety
// RUN: -m32 -DFORM=5 --property no-overflow
// RUN: -m32 -DFORM=5 --property unreach-call
// RUN: -m32 -DFORM=5 --property valid-memsafety
// RUN: -m64 -DFORM=5 --property no-overflow
// RUN: -m64 -DFORM=5 --property unreach-call
// RUN: -m64 -DFORM=5 --property valid-memsafety
// RUN: -m32 -DFORM=6 --property no-overflow
// RUN: -m32 -DFORM=6 --property unreach-call
// RUN: -m32 -DFORM=6 --property valid-memsafety
// RUN: -m64 -DFORM=6 --property no-overflow
// RUN: -m64 -DFORM=6 --property unreach-call
// RUN: -m64 -DFORM=6 --property valid-memsafety
// RUN: -m32 -DFORM=7 --property no-overflow
// RUN: -m32 -DFORM=7 --property unreach-call
// RUN: -m32 -DFORM=7 --property valid-memsafety
// RUN: -m64 -DFORM=7 --property no-overflow
// RUN: -m64 -DFORM=7 --property unreach-call
// RUN: -m64 -DFORM=7 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// The combining passes that settle overflow checks keep a comparison of two
// addresses one of integers: b may take a's address once a is freed (#2744).
#include <stdint.h>
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }

uintptr_t first;

int main(void) {
  char *a = malloc(16);
  if (!a)
    return 0;
  uintptr_t old = (uintptr_t)a;
  first = old;
  free(a);
  char *b = malloc(16);
  if (!b)
    return 0;
  uintptr_t new = (uintptr_t)b;
  int x = __VERIFIER_nondet_int();
  int same;
#if FORM == 1
  same = new == old;
#elif FORM == 2
  same = new - old == 0;
#elif FORM == 3
  same = new + 4 == old + 4;
#elif FORM == 4
  same = new <= old && new >= old;
#elif FORM == 5
  same = (x > 3 ? new : 1) == old;
#elif FORM == 6
  switch (new - old) {
  case 0: same = 1; break;
  default: same = 0;
  }
#else
  same = new == first;
#endif
  if (same) {
    x = x + 1;
    if (x == 5)
      reach_error();
    *(volatile int *)0 = x;
  }
  free(b);
  return x;
}
