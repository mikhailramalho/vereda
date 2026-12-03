// EXPECT: ^VERIFICATION FAILED$
// As model_wmem: wmemchr finds x first at a[1] only when x is not 10 (#773).
#include <wchar.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  wchar_t x = __VERIFIER_nondet_int();
  __VERIFIER_assume(x > 1 && x < 100);
  wchar_t a[4] = {10, x, 30, 0};
  __VERIFIER_assert(wmemchr(a, x, 4) == &a[1]);
  return 0;
}
