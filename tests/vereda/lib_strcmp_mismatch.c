// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// strcmp compares bytes as unsigned char, so every byte below 0x80 sorts first.
#include <string.h>

extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);

int main(void) {
  char left[] = {(char)__VERIFIER_nondet_uchar(), 0};
  char right[] = {(char)0x80, 0};
  unsigned char first = (unsigned char)left[0];
  int order = strcmp(left, right);
  __VERIFIER_assert((order < 0) == (first < 0x80));
  __VERIFIER_assert((order > 0) == (first > 0x80));
}
