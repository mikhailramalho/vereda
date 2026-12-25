// RUN: -m32 --property no-overflow
// RUN: -m32 --property unreach-call
// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property no-overflow
// RUN: -m64 --property unreach-call
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The program's own comparison of pointers stays one by object, although a
// comparison of integers elsewhere lets b take a's address (#2744).
#include <stdint.h>
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }

int main(void) {
  char *a = malloc(16);
  if (!a)
    return 0;
  uintptr_t old = (uintptr_t)a;
  free(a);
  char *b = malloc(16);
  if (!b)
    return 0;
  int x = __VERIFIER_nondet_int();
  if ((uintptr_t)b == old)
    x = 0;
  if (b == a) {
    x = x + 1;
    reach_error();
  }
  free(b);
  return x;
}
