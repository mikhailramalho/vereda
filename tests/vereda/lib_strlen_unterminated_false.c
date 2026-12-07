// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// RUN: -m64 --unwind 3 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
// EXPECT: array bounds violated
// EXPECT: function main
#include <string.h>
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char s[16];
  for (unsigned i = 0; i < sizeof(s); ++i)
    s[i] = (char)(__VERIFIER_nondet_uchar() | 1);
  size_t n = strlen(s);
  __VERIFIER_assert(n == 15);
}
