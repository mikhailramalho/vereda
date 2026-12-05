// RUN: --unwind 20
// RUN: -m32 --unwind 20
// The unknown-locale byte count ranges through MB_LEN_MAX (16).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>
static int via_va(char *s, size_t size, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsnprintf(s, size, f, ap);
  va_end(ap);
  return r;
}
int main(void) {
  char b[16];
  int n = 7;
  errno = 37;
  assert(snprintf(b, sizeof b, "%lc%n", (wint_t)'A', &n) == 1);
  assert(n == 1 && errno == 37);
  assert(snprintf(b, sizeof b, "%lc%n", (wint_t)0xe0041, &n) == 0);
  assert(n == 0 && errno == 37);
  wchar_t w[] = {0x100, 0};
  assert(snprintf(b, sizeof b, "%ls%n", w, &n) < 0 && errno == EILSEQ);
  errno = 37;
  assert(via_va(b, sizeof b, "%lc%n", (wint_t)0x100, &n) < 0);
  assert(errno == EILSEQ);
  errno = 37;
  assert(sprintf(b, "%ls%n", w, &n) < 0 && errno == EILSEQ);
  setlocale(LC_CTYPE, "C.UTF-8");
  errno = 37;
  int r = snprintf(b, sizeof b, "%ls%n", w, &n);
  assert(r < 0 ? errno == EILSEQ : errno == 37);
  wchar_t invalid[] = {0xd800, 0};
  errno = 37;
  r = snprintf(b, sizeof b, "%ls%n", invalid, &n);
  assert(r < 0 ? errno == EILSEQ : errno == 37);
}
