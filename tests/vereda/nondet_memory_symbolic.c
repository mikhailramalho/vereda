// EXPECT: ^VERIFICATION SUCCESSFUL$
// __VERIFIER_nondet_memory with a symbolic size changes the bytes below it
// and leaves the others (#760).
#include <stddef.h>
extern void __VERIFIER_nondet_memory(void *mem, size_t size);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned char buf[64];
  for (int i = 0; i < 64; i++)
    buf[i] = 7;
  unsigned long n = __VERIFIER_nondet_ulong(), k = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n <= 64 && k >= n && k < 64);
  __VERIFIER_nondet_memory(buf, n);
  __VERIFIER_assert(buf[k] == 7);
  return 0;
}
