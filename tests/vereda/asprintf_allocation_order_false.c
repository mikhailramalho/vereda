// RUN: -m32 --unwind 320
// RUN: -m64 --unwind 320
// MODE: CORE
// EXPECT: ^VERIFICATION FAILED$
// Native allocation failure while growing the output can precede this %n.
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char *p;
  int before = 7, after = 7;
  int r = asprintf(&p, "%300c%n%ls%n", 'A', &before, w, &after);
  assert(before == 300);
  if (r >= 0)
    free(p);
}
