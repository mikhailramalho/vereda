// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned c = __VERIFIER_nondet_uint();
  // Neither ASCII nor a Unicode tag character, which glibc skips.
  __VERIFIER_assume(c > 127 && (c < 0xE0000 || c > 0xE007F));
  int n = 7;
  printf("%lc%n", (wint_t)c, &n);
  assert(n == 7);
  wchar_t w[] = {(wchar_t)c, 0};
  printf("%ls%n", w, &n);
  assert(n == 7);
}
