// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure:.*bounds
#include <stdint.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wmempcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  wchar_t d[1] = {0}, s[1] = {0};
  size_t cap = __VERIFIER_nondet_ulong();
  size_t n = SIZE_MAX / sizeof(wchar_t) + 1;
  __VERIFIER_assume(cap == n);
  // A byte-count multiplication would wrap to zero and hide the access.
  __wmempcpy_chk(d, s, n, cap);
}
