// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^FALSE_MEMTRACK$
// An unaligned pointer is no reference at the end of the program.
#include <stdlib.h>
struct __attribute__((packed)) packed {
  char c;
  void *p;
} *h;
void f(void) {}
int main(void) {
  h = malloc(sizeof *h);
  if (!h)
    return 0;
  h->p = malloc(1);
  f();
  return 0;
}
