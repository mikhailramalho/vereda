// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: [Nn][Uu][Ll][Ll] pointer
#include <stddef.h>
#include <string.h>
unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
int main(void) {
  // strncpy's padding is a bulk fill even when no source byte is copied.
  // Continuing past the null check must retain the failure, at either width.
  char byte;
  char *p = __VERIFIER_nondet_uint() ? &byte : NULL;
  __VERIFIER_assume(p == NULL);
  strncpy(p, "", (size_t)-4);
  return 0;
}
