// EXPECT: ^VERIFICATION FAILED$
// A low start can satisfy an address guard even if the object crosses a page.
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

extern void __VERIFIER_assume(int);

int main(void) {
  char *p = malloc(16);
  char *q = malloc(8192);
  __VERIFIER_assume(p && q && (uintptr_t)p < 1024 && (uintptr_t)q < 2048);
  assert(0);
}
