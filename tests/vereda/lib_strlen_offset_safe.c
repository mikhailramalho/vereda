// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion
#include <string.h>
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char s[32];
  for (unsigned i = 0; i < sizeof(s); ++i)
    s[i] = __VERIFIER_nondet_uchar();
  s[31] = 0;
  size_t n = strlen(s + 8);
  char *alias = s + 8;
  *alias = 0;
  __VERIFIER_assert(n < 24 && strlen(s + 8) == 0);
  *alias = 1;
  __VERIFIER_assert(strlen(s + 8) > 0);
}
