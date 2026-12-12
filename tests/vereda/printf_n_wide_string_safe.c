// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// %ls writes at most its precision in bytes, and otherwise at most
// MB_LEN_MAX bytes per wide character before one known to be zero
// (#1390).
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0;
  wchar_t w[4] = {__VERIFIER_nondet_int(), __VERIFIER_nondet_int(), __VERIFIER_nondet_int(), 0};
  printf("%ls%n", w, &n);
  assert(n >= 0 && n <= 3 * 16);
  n = 0;
  wchar_t v[8];
  for (int i = 0; i < 8; ++i)
    v[i] = __VERIFIER_nondet_int();
  printf("%ls|%.5ls%n", L"abc", v, &n);
  assert(n >= 0 && n <= 3 * 16 + 1 + 5);
  return 0;
}
