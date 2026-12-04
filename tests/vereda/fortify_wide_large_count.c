// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern wchar_t *__wmemcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmemmove_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmempcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcsncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcpncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
#define N 2000
wchar_t a[N], b[N], c[N];
int main(void) {
  // As glibc, the checked copies call the plain ones after the count check,
  // so a large count answers as fast as plain wmemcpy, not element by element.
  b[N / 2] = 7;
  __wmemcpy_chk(a, b, N, N);
  assert(a[N / 2] == 7);
  assert(__wmempcpy_chk(c, b, N, N) == c + N && c[N / 2] == 7);
  __wmemmove_chk(a + 1, a, N - 1, N - 1);
  assert(a[N / 2 + 1] == 7);
  __wcsncpy_chk(a, b, N, N);
  assert(a[N / 2 + 1] == 0);
  assert(__wcpncpy_chk(c, b, N, N) == c && c[N / 2] == 0);
}
