// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__stpncpy_chk(char *, const char *, size_t, size_t);
int main(void) {
  char d[6] = "xxxx", s[3] = "ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 3 && cap <= 6);
  assert(__stpncpy_chk(d, s, 3, cap) == d + 2);
  assert(d[0] == 'a' && d[1] == 'b' && d[2] == 0 && d[3] == 'x');
}
