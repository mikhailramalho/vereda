// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__strcpy_chk(char *, const char *, size_t);
int main(void) {
  char a[4] = {0}, b[4] = "abc";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap <= 3);
  __strcpy_chk(a, b, cap);
  assert(0);
}
