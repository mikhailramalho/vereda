// RUN: --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stddef.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static unsigned char dst[1048608], src[1048608];

int main(void) {
  size_t n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 0 && n <= sizeof(dst));
  memset(dst, 0, sizeof(dst));
  memset(src, 7, sizeof(src));
  if (__VERIFIER_nondet_uint())
    memcpy(dst, src, n);
  if (__VERIFIER_nondet_uint())
    memset(dst, 9, n);
  __VERIFIER_assert(dst[0] == 0);
  return 0;
}
