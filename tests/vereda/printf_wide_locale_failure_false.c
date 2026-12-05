// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  int n = 7;
  setlocale(LC_ALL, "");
  printf("%ls%n", w, &n);
  // Locale changes can fail or leave an encoding that rejects this value.
  assert(n != 7);
}
