// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  wchar_t w[] = {__VERIFIER_nondet_int(), 0};
  int last = -1;
  printf("%ls%n", w, &last);
  assert(last == -1);
}
