// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int change = __VERIFIER_nondet_int();
  if (change)
    setlocale(LC_CTYPE, "C.UTF-8");
  wchar_t w[] = {0x100, 0};
  int n = 7;
  printf("%ls%n", w, &n);
  if (!change)
    assert(n == 7);
}
