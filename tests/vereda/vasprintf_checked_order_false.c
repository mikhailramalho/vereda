// RUN: -m32 --unwind 320
// RUN: -m64 --unwind 320
// EXPECT: ^VERIFICATION FAILED$
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
extern int __vasprintf_chk(char **, int, const char *, va_list);
static int call(char **p, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = __vasprintf_chk(p, 0, f, ap);
  va_end(ap);
  return r;
}
int main(void) {
  wchar_t w[] = {0x100, 0};
  char *p = (char *)w;
  int before = 7, after = 7;
  int r = call(&p, "%300c%n%ls%n", 'A', &before, w, &after);
  if (r < 0)
    assert(before == 300);
  else
    free(p);
}
