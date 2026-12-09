// RUN: -m32 --unwind 8
// RUN: -m64 --unwind 8
// MODE: CORE
// Encoding failure and allocation failure both stop before the count store.
// EXPECT: ^VERIFICATION FAILED$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char *p = (char *)w;
  int n = 7;
  int r = asprintf(&p, "%ls%n", w, &n);
  assert(n != 7);
  if (r >= 0)
    free(p);
}
