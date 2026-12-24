// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// Memory from outside the program may or may not be allocated, so neither
// answer may end every path.
#include <assert.h>
#include <stddef.h>
int __VERIFIER_is_allocated(const void *, size_t);
extern char *outside(void);
int main(void) {
  char *o = outside();
  if (!o || !__VERIFIER_is_allocated(o, 1)) return 0;
  assert(0);
}
