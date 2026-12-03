// EXPECT: ^VERIFICATION SUCCESSFUL$
// As nondet_memory_symbolic, into a heap object of a symbolic size (#760).
#include <stddef.h>
#include <stdlib.h>
extern void __VERIFIER_nondet_memory(void *mem, size_t size);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= 2 && n <= 4096);
  unsigned char *p = malloc(n);
  if (!p)
    return 0;
  p[n - 1] = 7;
  __VERIFIER_nondet_memory(p, n - 1);
  __VERIFIER_assert(p[n - 1] == 7);
  free(p);
  return 0;
}
