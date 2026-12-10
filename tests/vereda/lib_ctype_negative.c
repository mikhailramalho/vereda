// A negative char other than EOF is outside what C defines for tolower and
// toupper (C17 7.4p1); glibc reads its tables there, which hold the entry
// of the same byte as unsigned char, and no sanitizer reports the call.
// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <ctype.h>
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int c = __VERIFIER_nondet_int();
  __VERIFIER_assume(c >= -128 && c < EOF);
  __VERIFIER_assert((tolower)(c) == c + 256 && (toupper)(c) == c + 256);
  __VERIFIER_assert((*__ctype_tolower_loc())[-100] == 156 && (*__ctype_toupper_loc())[-2] == 254);
  __VERIFIER_assert((tolower)(EOF) == EOF && (toupper)(EOF) == EOF);
  __VERIFIER_assert((tolower)(-129) == -129 && (toupper)(256) == 256);
  __VERIFIER_assert(!(isalpha)(c) && !(*__ctype_b_loc())[-100]);
  return 0;
}
