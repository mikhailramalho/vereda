// EXPECT: ^VERIFICATION SUCCESSFUL$
// The wide-character memory and string functions (#773), with nondet
// contents so that nothing folds.
#include <wchar.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  wchar_t x = __VERIFIER_nondet_int();
  __VERIFIER_assume(x > 10 && x < 100);
  wchar_t a[5] = {10, x, 30, x, 0};
  __VERIFIER_assert(wmemchr(a, x, 5) == &a[1]);
  __VERIFIER_assert(wmemchr(a, x, 1) == 0);
  __VERIFIER_assert(wmemchr(a, 1, 5) == 0);
  __VERIFIER_assert(a[0] == 10 && a[1] == x && a[2] == 30);
  __VERIFIER_assert(wcschr(a, x) == &a[1]);
  __VERIFIER_assert(wcschr(a, 0) == &a[4]);
  __VERIFIER_assert(wcschr(a, 1) == 0);
  __VERIFIER_assert(wcsrchr(a, x) == &a[3]);
  __VERIFIER_assert(wcsrchr(a, 0) == &a[4]);
  wchar_t wide[] = {0x100, -1, 0xff, 0};
  __VERIFIER_assert(wcsrchr(wide, 0x100) == wide);
  __VERIFIER_assert(wcsrchr(wide, -1) == wide + 1);
  wchar_t b[5] = {10, x, 30, x + 1, 0};
  __VERIFIER_assert(wmemcmp(a, b, 3) == 0);
  __VERIFIER_assert(wmemcmp(a, b, 4) < 0 && wmemcmp(b, a, 4) > 0);
  __VERIFIER_assert(wcscmp(a, b) < 0 && wcscmp(b, a) > 0 && wcscmp(a, a) == 0);
  wchar_t c[5];
  __VERIFIER_assert(wmemset(c, x, 5) == c);
  __VERIFIER_assert(c[0] == x && c[4] == x);
  __VERIFIER_assert(wmemcpy(c, a, 3) == c);
  __VERIFIER_assert(c[0] == 10 && c[1] == x && c[2] == 30 && c[3] == x);
  __VERIFIER_assert(wmemmove(a + 1, a, 3) == a + 1); // overlapping
  __VERIFIER_assert(a[0] == 10 && a[1] == 10 && a[2] == x && a[3] == 30 && a[4] == 0);
  return 0;
}
