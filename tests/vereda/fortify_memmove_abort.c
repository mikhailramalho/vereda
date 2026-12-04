// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void *__memmove_chk(void *, const void *, size_t, size_t);
int main(void) {
  char a[4] = {0}, b[4] = "abc";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap <= 2);
  __memmove_chk(a, b, 3, cap);
  assert(0);
}
