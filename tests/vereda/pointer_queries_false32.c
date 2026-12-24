// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stddef.h>
int __VERIFIER_is_allocated(const void *, size_t);
unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[8];
  unsigned i = __VERIFIER_nondet_uint();
  if (i > 8) return 0;
  assert(__VERIFIER_is_allocated(a + i, 1));
}
