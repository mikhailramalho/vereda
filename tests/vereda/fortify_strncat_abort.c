// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
int main(void) {
  char d[6] = "q", s[3] = "ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap <= 1);
  __strncat_chk(d, s, 2, cap);
  assert(0);
}
