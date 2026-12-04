// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  // A tag character neither fails nor hides a later failure, nor uses up
  // the precision.
  int n = 7;
  wchar_t w[] = {0xE0041, 0x100, 0};
  printf("%ls%n", w, &n);
  assert(n == 7);
  wchar_t v[] = {0xE0041, 'A', 0x100, 0};
  printf("%.2ls%n", v, &n);
  assert(n == 7);
  printf("%lc%n", (wint_t)0xE0080, &n);
  assert(n == 7);
  printf("%lc%n", (wint_t)0xDFFFF, &n);
  assert(n == 7);
}
