// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// What a contract asks of a pointer: whether bytes at it are allocated, and
// which object and offset it names.
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
size_t __VERIFIER_pointer_object(const void *);
size_t __VERIFIER_pointer_offset(const void *);
unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
int main(void) {
  char a[8], b[8];
  unsigned i = __VERIFIER_nondet_uint(), n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i <= 8 && n <= 16);
  assert(__VERIFIER_is_allocated(a + i, n) == (i + n <= 8));
  assert(__VERIFIER_pointer_object(a + i) == __VERIFIER_pointer_object(a));
  assert(__VERIFIER_pointer_object(a) != __VERIFIER_pointer_object(b));
  assert(__VERIFIER_pointer_offset(a + i) == i);
  assert(!__VERIFIER_is_allocated(NULL, 1));
  char *h = malloc(4);
  if (h) {
    assert(__VERIFIER_is_allocated(h, 4) && !__VERIFIER_is_allocated(h, 5));
    free(h);
    assert(!__VERIFIER_is_allocated(h, 1));
  }
}
