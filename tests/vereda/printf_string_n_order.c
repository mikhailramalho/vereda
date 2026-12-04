// A preceding %n store changes the bytes that a later %s reads.
// RUN: -m32
// RUN: -m64
// RUN: --ub-pointer-check=false
// RUN: --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <string.h>
#include <wchar.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  union { int n; char s[4]; } u;
  memset(u.s, 'a', sizeof(u.s));
  printf("%n%s", &u.n, u.s);
  __VERIFIER_assert(u.n == 0);
  wchar_t badWide[1] = {0x100};
  char unterminated[3] = {'a', 'b', 'c'};
  int untouched = 7;
  printf("%ls%s%n", badWide, unterminated, &untouched);
  __VERIFIER_assert(untouched == 7);
  int precision = __VERIFIER_nondet_int();
  __VERIFIER_assume(precision >= 0 && precision <= 1);
  untouched = 7;
  printf("%.*ls%s%n", precision, badWide, "", &untouched);
  if (precision == 1) {
    __VERIFIER_assert(untouched == 7);
    if (untouched != 7) reach_error();
  }
}
