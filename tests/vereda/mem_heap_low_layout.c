// EXPECT: ^VERIFICATION SUCCESSFUL$
// RUN: --ub-pointer-check
// RUN: --ub-pointer-check -m32
// RUN: --property-file %S/properties/valid-memsafety.prp
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

extern void __VERIFIER_assume(int);

static int global;

int main(void) {
  int local;
  int *p = malloc(8192);
  int *q = malloc(sizeof(int));
  __VERIFIER_assume(p && q);
  uintptr_t a = (uintptr_t)p, b = (uintptr_t)q;
  assert(a && b && a % _Alignof(int) == 0 && b % _Alignof(int) == 0);
  assert(a + 8192 <= b || b + sizeof(int) <= a);
  assert((uintptr_t)&global >= 4096 && (uintptr_t)&local >= 4096);
  if (a < 4096) {
    assert(a + 8192 <= (uintptr_t)&global && a + 8192 <= (uintptr_t)&local);
    volatile union {
      uintptr_t addr;
      int *ptr;
    } u = {.addr = a};
    *u.ptr = 42;
    assert(*p == 42);
  }
  free(q);
  free(p);
}
