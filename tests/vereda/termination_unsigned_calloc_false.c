// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The actual calloc extent is the product, even with a weaker annotation.
#include <stddef.h>
void *calloc(size_t, size_t) __attribute__((alloc_size(1)));
int main(void) {
  volatile char *p = calloc(1, 256);
  if (!p) return 0;
  unsigned char i = 0;
  for (;;) { p[i] = 1; ++i; }
}
