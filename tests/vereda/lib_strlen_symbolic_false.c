// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
// EXPECT: function main
// EXPECT: __VERIFIER_assert
#include <string.h>
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char s[16];
  for (unsigned i = 0; i < sizeof(s); ++i)
    s[i] = __VERIFIER_nondet_uchar();
  s[0] |= 1;
  s[1] |= 1;
  s[2] |= 1;
  s[3] |= 1;
  s[15] = 0;
  size_t expected = 15;
  if (!s[14]) expected = 14;
  if (!s[13]) expected = 13;
  if (!s[12]) expected = 12;
  if (!s[11]) expected = 11;
  if (!s[10]) expected = 10;
  if (!s[9]) expected = 9;
  if (!s[8]) expected = 8;
  if (!s[7]) expected = 7;
  if (!s[6]) expected = 6;
  if (!s[5]) expected = 5;
  if (!s[4]) expected = 4;
  if (!s[3]) expected = 3;
  if (!s[2]) expected = 2;
  if (!s[1]) expected = 1;
  if (!s[0]) expected = 0;
  size_t n = strlen(s);
  __VERIFIER_assert(n != expected);
}
