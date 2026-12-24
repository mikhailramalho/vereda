// RUN:
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A length of a type wider than a pointer counts in full, constant or not.
#include <assert.h>
typedef unsigned __int128 wide;
int __VERIFIER_is_allocated(const void *, wide);
unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[4];
  wide n = ((wide)1 << 64) + 1 - 1 + __VERIFIER_nondet_uint() % 4;
  assert(!__VERIFIER_is_allocated(a, ((wide)1 << 64) + 1));
  assert(!__VERIFIER_is_allocated(a, n));
  assert(__VERIFIER_is_allocated(a, 4));
}
