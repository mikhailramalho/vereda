// RUN: --property valid-memsafety
// RUN: --property valid-memsafety -D MEMCHR
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
// A constant string does not make the read valid at any offset or for any
// size: the fold to a formula in i drops the read past the array.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
static const char t[] = "abc";
int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  if (i > 5)
    return 0;
#ifdef MEMCHR
  return memchr(t, 'z', i) != 0;
#else
  return strlen(t + i) == 0;
#endif
}
