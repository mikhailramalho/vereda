// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure:.*(bounds|expired)
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__stpcpy_chk(char *, const char *, size_t);
int main(void) {
  char d[1] = {0}, s[3] = "ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 4 && cap <= 6);
  __stpcpy_chk(d, s, cap);
}
