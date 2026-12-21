// RUN: -m32
// RUN: -m64
// RUN: --k-induction
// EXPECT: ^VERIFICATION FAILED$
// As chain_order_loop.c, for two heap blocks.
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char *p = malloc(4), *q = malloc(4);
  if (!p || !q) return 0;
  assert((uintptr_t)p < (uintptr_t)q);
  int x = 0;
  while (__VERIFIER_nondet_int()) x++;
  return 0;
}
