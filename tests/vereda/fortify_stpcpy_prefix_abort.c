// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__stpcpy_chk(char *, const char *, size_t);
int main(void) {
  char d[1] = {0}, s[4] = "abc";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap == 2);
  // Narrow strcpy/stpcpy size the source and abort before copying,
  // even though the actual destination is smaller than the supplied bound.
  __stpcpy_chk(d, s, cap);
  assert(0);
}
