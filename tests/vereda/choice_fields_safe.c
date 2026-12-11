// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A choice of two elements of an array of 12-byte structs, kept as one array per
// field, then the same choice on the negated condition: both read and write the
// fields' known bytes (#1365).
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
  __VERIFIER_assert(arr[0].c == 9 || arr[1].c == 9);
  __VERIFIER_assert(arr[i].c == 0 && arr[j].a == 0 && arr[2].b == 6);
}
