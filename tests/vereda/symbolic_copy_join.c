// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
#include <stddef.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static unsigned char dst[1048608], src[1048608];

int main(void) {
  size_t n = __VERIFIER_nondet_uint();
  size_t k = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= sizeof(dst));
  __VERIFIER_assume(k < sizeof(dst));
  memset(dst, 0, sizeof(dst));
  memset(src, 7, sizeof(src));
  unsigned expected = 0;
  if (__VERIFIER_nondet_uint()) {
    memcpy(dst, src, n);
    expected = k < n ? 7 : 0;
  }
  if (__VERIFIER_nondet_uint()) {
    memset(dst, 9, n);
    expected = k < n ? 9 : expected;
  }
  __VERIFIER_assert(dst[k] == expected);
  return 0;
}
