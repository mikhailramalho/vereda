// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// A length no pointer can count is not cut to its low bits.
#include <assert.h>
typedef unsigned long long wide;
int __VERIFIER_is_allocated(const void *, wide);
int main(void) {
  char a[4];
  assert(__VERIFIER_is_allocated(a, ((wide)1 << 32) + 1));
}
