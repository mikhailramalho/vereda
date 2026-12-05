// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
// Not given: it may call setlocale(LC_ALL, "C.UTF-8").
extern void init(void);
int main(void) {
  init();
  wchar_t w[] = {0x100, 0};
  int n = 7;
  printf("%ls%n", w, &n);
  assert(n == 7);
}
