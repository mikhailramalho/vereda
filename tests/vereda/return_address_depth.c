// EXPECT: ^VERIFICATION SUCCESSFUL$
// Higher depths can be unavailable; storing their opaque value still works.
#include <assert.h>
static void *volatile saved;
int main(void) {
  void *p = __builtin_return_address(100);
  saved = p;
  assert(saved == p);
}
