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
// EXPECT: ^VERIFICATION FAILED$
// Addresses stored and read back within a block are compared as integers, so
// that b is seen to take a's address once a is freed (#2744).
#include <stdint.h>
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }

uintptr_t first, second;
char *text;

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
  first = old;
  same = new == first;
#elif FORM == 2
  first = old;
  second = new;
  same = first - second == 0;
#elif FORM == 3
  first = old;
  second = first;
  same = second == new;
#else
  text = b;
  first = old;
  same = *(uintptr_t *)&text == first;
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
