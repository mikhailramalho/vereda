// RUN: -m32 --force-malloc-success
// RUN: -m64 --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A reused address belongs to the newer allocation. Keeping the old
// owner through the integer would incorrectly report use after free.
#include <stdint.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

__attribute__((noinline)) static unsigned char *field(uintptr_t base) {
  return (unsigned char *)(base + 3);
}

int main(void) {
  unsigned char *a = malloc(16), *b = malloc(16), *c = malloc(16);
  unsigned i = __VERIFIER_nondet_uint();
  unsigned char *p = i == 0 ? a : i == 1 ? b : c;
  uintptr_t saved = (uintptr_t)p;
  free(p);
  unsigned char *q = malloc(16);
  if ((uintptr_t)q == saved) {
    q[3] = 9;
    __VERIFIER_assert(*field(saved) == 9);
  }
}
