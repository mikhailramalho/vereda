// RUN: -m32 --unwind 8
// RUN: -m64 --unwind 8
// MODE: CORE
// Issue #936: the sizing pass changes the source before the output pass.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {'A', 0};
  char *p;
  int r = asprintf(&p, "%ls%n", w, (int *)&w[0]);
  if (r >= 0) {
    assert(r == 1 && w[0] == 1 && p[0] == 'A' && p[1] == 0);
    free(p);
  }
}
