// RUN: --property valid-memsafety
// RUN: --property valid-memsafety -D MEMCHR
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of lib_folded_offset_false.c: i stays in the array.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
static const char t[] = "abc";
int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  if (i > 3)
    return 0;
#ifdef MEMCHR
  return memchr(t, 'z', i) != 0;
#else
  return strlen(t + i) == 0;
#endif
}
