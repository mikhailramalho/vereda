// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
// EXPECT: __VERIFIER_assert
#include <string.h>
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char s[32];
  for (unsigned i = 0; i < sizeof(s); ++i)
    s[i] = __VERIFIER_nondet_uchar();
  s[8] |= 1;
  s[9] |= 1;
  s[10] |= 1;
  s[11] |= 1;
  s[31] = 0;
  size_t n = strlen(s + 8);
  char *alias = s + 8;
  *alias = 0;
  __VERIFIER_assert(n >= 24);
  *alias = 1;
  __VERIFIER_assert(strlen(s + 8) > 0);
}
