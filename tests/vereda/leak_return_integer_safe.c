// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The end of a block, a masked address and unaligned bytes, turned back after a return.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t end, *mask;
char raw[1 + sizeof(uintptr_t)];
void f(void) {}
int main(void) {
  char *a = malloc(4), *b = malloc(4), *c = malloc(4);
  mask = malloc(sizeof *mask);
  if (!a || !b || !c || !mask)
    abort();
  end = (uintptr_t)a + 4;
  *mask = (uintptr_t)b ^ 0xffff;
  memcpy(raw + 1, &c, sizeof c);
  a = b = c = 0;
  f();
  memcpy(&c, raw + 1, sizeof c);
  free((char *)end - 4);
  free((void *)(*mask ^ 0xffff));
  free(c);
  free(mask);
  return 0;
}
