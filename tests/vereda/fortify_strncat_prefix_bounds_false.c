// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure:.*bounds
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
int main(void) {
  char d[1] = {0}, s[4] = "abc";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap == 2);
  // The second copied character is outside d before the supplied bound
  // would abort on the third character.
  __strncat_chk(d, s, 3, cap);
}
