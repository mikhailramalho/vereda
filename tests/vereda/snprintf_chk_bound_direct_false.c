// RUN: -m32 --unwind 16
// RUN: -m64 --unwind 16
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
extern int __snprintf_chk(char *, size_t, int, size_t, const char *, ...);
extern int __vsnprintf_chk(char *, size_t, int, size_t, const char *, va_list);
static int checked(char *s, size_t n, int flag, size_t slen, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = __vsnprintf_chk(s, n, flag, slen, f, ap);
  va_end(ap);
  return r;
}
int main(void) {
  char b[2];
  int r = __snprintf_chk(b, 2, 0, 2, "x");
  assert(r != 1);
}
