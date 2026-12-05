// RUN: --unwind 8
// MODE: KNOWNBUG
// Allocating wrappers retain their legacy conversion path.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char *p = (char *)w;
  int n = 7;
  assert(asprintf(&p, "%ls%n", w, &n) < 0);
  assert(p == 0 && n == 7);
}
