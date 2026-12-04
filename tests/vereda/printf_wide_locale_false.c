// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  int last = -1;
  setlocale(LC_CTYPE, "C.UTF-8");
  printf("%ls%n", w, &last);
  // A successful conversion in the new locale can reach the count store.
  assert(last == -1);
}
