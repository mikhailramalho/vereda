// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// No object reaches into the last page, where the error pointers lie, so
// no pointer into a or one past it is one; the compares observe nothing.
#include <stdint.h>
void reach_error(void) { __builtin_abort(); }
char a[4];
static int is_err(const void *p) { return (uintptr_t)p >= (uintptr_t)-4095; }
int main(void) {
  if (is_err(a) || is_err(a + 4))
    reach_error();
  return 0;
}
