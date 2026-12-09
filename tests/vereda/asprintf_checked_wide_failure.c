// RUN: -m32 --unwind 8
// RUN: -m64 --unwind 8
// MODE: CORE
// Encoding failure and allocation failure both stop before the count store.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
extern int __asprintf_chk(char **, int, const char *, ...);
int main(void) {
  wchar_t w[] = {0x100, 0};
  char *p = (char *)w;
  int n = 7;
  assert(__asprintf_chk(&p, 0, "%ls%n", w, &n) < 0);
  assert(p == 0 && n == 7);
}
