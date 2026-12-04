// Reusing a size model must still prove the size on each memory operation.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

unsigned char a[9], b[9];

int main(void) {
  size_t n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n == 4 || n == 8);
  memset(a, 1, n);
  memset(b, 2, n);
  __VERIFIER_assert(a[n - 1] == 1 && b[n - 1] == 2);
  __VERIFIER_assert(a[n] == 0 && b[n] == 0);
}
