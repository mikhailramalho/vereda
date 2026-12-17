// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: dereference failure: NULL pointer on DST
// EXPECT-NOT: NULL pointer on SRC
// EXPECT: ^VERIFICATION FAILED$
// The destination check still sees malloc failure before the copy uses
// the non-null destination for its byte effects.
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);
unsigned char src[8192];

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (!n || n > sizeof src)
    return 0;
  unsigned char *dst = malloc(n);
  memcpy(dst, src, n);
  free(dst);
}
