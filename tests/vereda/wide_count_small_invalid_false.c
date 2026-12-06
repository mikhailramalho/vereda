// RUN: --unwind 4 -DCASE=0
// RUN: --unwind 4 -DCASE=1
// RUN: --unwind 4 -DCASE=2
// RUN: --unwind 4 -DCASE=0 -m32
// RUN: --unwind 4 -DCASE=1 -m32
// RUN: --unwind 4 -DCASE=2 -m32
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
#include <wchar.h>
wchar_t *expired;
void leave(void) {
  wchar_t local[2] = {0};
  expired = local;
}
int main(void) {
  wchar_t s[2] = L"a", d[1] = {0};
#if CASE == 0
  wmemcpy(d, s, 2);
#elif CASE == 1
  wmemmove((wchar_t *)L"read only", s, 2);
#else
  leave();
  wcsncpy(expired, s, 2);
#endif
}
