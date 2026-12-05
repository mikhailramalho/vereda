// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
static int via_va(char *b, size_t size, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsnprintf(b, size, f, ap);
  va_end(ap);
  return r;
}
static int unbounded_va(char *b, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsprintf(b, f, ap);
  va_end(ap);
  return r;
}
int main(void) {
  wchar_t w[] = {'A', 0x100, 'B', 0};
  char b[32] = "XXXXXXXXXXXXXXXX";
  int n = 7;
  assert(snprintf(b, sizeof b, "P%ls%nZ", w, &n) < 0);
  assert(n == 7 && b[0] == 'P' && b[1] == 0 && b[2] == 'X');
  assert(via_va(b, sizeof b, "P%lc%nZ", (wint_t)0x100, &n) < 0);
  assert(n == 7 && b[0] == 'P' && b[1] == 0);
  assert(sprintf(b, "P%ls%nZ", w, &n) < 0 && n == 7);
  assert(unbounded_va(b, "P%lc%nZ", (wint_t)0x100, &n) < 0 && n == 7);
  assert(snprintf(b, sizeof b, "%ls%n", w, (int *)0) < 0);
  int before = 7, after = 7;
  assert(snprintf(b, sizeof b, "P%n%ls%nZ", &before, w, &after) < 0);
  assert(before == 1 && after == 7);
  b[0] = 'X';
  assert(snprintf(b, 0, "%ls%n", w, &n) < 0 && n == 7 && b[0] == 'X');
  assert(snprintf(b, 1, "P%ls%n", w, &n) < 0 && n == 7 && b[0] == 0);
  assert(snprintf(b, sizeof b, "P%.0ls%nZ", w, &n) == 2);
  assert(n == 1 && strcmp(b, "PZ") == 0);
  assert(snprintf(b, sizeof b, "P%.1ls%nZ", w, &n) == 3);
  assert(n == 2 && strcmp(b, "PAZ") == 0);
  n = 7;
  assert(snprintf(b, sizeof b, "P%.2ls%nZ", w, &n) < 0);
  assert(n == 7 && strcmp(b, "P") == 0);
  assert(snprintf(b, sizeof b, "P%5ls%nZ", w, &n) < 0);
  assert(n == 7 && strcmp(b, "P      ") == 0);
  assert(snprintf(b, sizeof b, "P%-5ls%nZ", w, &n) < 0);
  assert(n == 7 && strcmp(b, "P") == 0);
  assert(snprintf(b, sizeof b, "P%5.2ls%nZ", w, &n) < 0);
  assert(n == 7 && strcmp(b, "P") == 0);
  wchar_t tag[] = {0xe0041, 'A', 0};
  assert(snprintf(b, sizeof b, "P%ls%nZ", tag, &n) == 3);
  assert(n == 2 && strcmp(b, "PAZ") == 0);
  assert(snprintf(b, sizeof b, "P%lc%nZ", (wint_t)0xe0041, &n) == 2);
  assert(n == 1 && strcmp(b, "PZ") == 0);
  wchar_t alias[] = {0x100, 0};
  assert(snprintf(b, sizeof b, "%n%ls%n", (int *)&alias[0], alias, &n) == 0);
  assert(alias[0] == 0 && n == 0 && b[0] == 0);
}
