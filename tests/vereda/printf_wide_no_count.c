// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
extern void *__VERIFIER_nondet_pointer(void);
int main(void) {
  wchar_t *p = __VERIFIER_nondet_pointer();
  // These strings contain literal n, an escaped %n, or a wide suffix after
  // the last actual %n. None requires wide-input analysis for count effects.
  printf("literal n %%n %ls", p);
  int n = -1;
  printf("%n literal n %ls", &n, p);
  assert(n == 0);
}
