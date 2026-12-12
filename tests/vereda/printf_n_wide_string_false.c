// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// The bounds of printf_n_wide_string_safe.c are not too tight: three
// ASCII characters write three bytes, and the precision stops the string.
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0;
#if CASE == 1
  wchar_t w[4] = {__VERIFIER_nondet_int(), __VERIFIER_nondet_int(), __VERIFIER_nondet_int(), 0};
  printf("%ls%n", w, &n);
  assert(n < 3);
#else
  wchar_t w[6] = {__VERIFIER_nondet_int(), __VERIFIER_nondet_int(), __VERIFIER_nondet_int(),
                  __VERIFIER_nondet_int(), __VERIFIER_nondet_int(), __VERIFIER_nondet_int()};
  printf("%.5ls%n", w, &n);
  assert(n < 5);
#endif
  return 0;
}
