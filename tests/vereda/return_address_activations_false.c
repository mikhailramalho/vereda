// EXPECT: ^VERIFICATION FAILED$
// Separate activations must not be forced to have the same return address.
#include <assert.h>
__attribute__((noinline)) static void *address(void) {
  return __builtin_return_address(0);
}
int main(void) {
  void *a = address();
  void *b = address();
  assert(a == b);
}
