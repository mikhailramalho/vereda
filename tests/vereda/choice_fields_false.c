// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// As choice_fields_safe: the store to arr[j].c may be to arr[0].
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int a, b, c; };
int main(void) {
  struct S arr[4];
  memset(arr, 0, sizeof arr);
  arr[0].b = 5; arr[1].b = 5; arr[2].b = 6;
  unsigned i = __VERIFIER_nondet_uint() ? 0 : 1;
  __VERIFIER_assert(arr[i].b == 5);
  unsigned j = i == 0 ? 1 : 0;
  __VERIFIER_assert(arr[j].b == 5);
  arr[j].c = 9;
  __VERIFIER_assert(arr[0].c == 0);
}
