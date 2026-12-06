// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern wchar_t *wcpncpy(wchar_t *, const wchar_t *, size_t);
int main(void) {
  wchar_t d[4] = L"abc", s[3] = L"xy";
  const wchar_t *r = L"read only";
  assert(wmemcpy((wchar_t *)r, 0, 0) == r);
  assert(wmemmove(0, 0, 0) == 0);
  assert(wcpncpy((wchar_t *)r, 0, 0) == r);
  assert(wmemcpy(d, s, 3) == d);
  assert(d[0] == L'x' && d[1] == L'y' && d[2] == 0);
  assert(wmemmove(d + 1, d, 3) == d + 1);
  assert(d[1] == L'x' && d[2] == L'y' && d[3] == 0);
  assert(wcpncpy(d, L"", 4) == d);
  assert(d[0] == 0 && d[1] == 0 && d[2] == 0 && d[3] == 0);
}
