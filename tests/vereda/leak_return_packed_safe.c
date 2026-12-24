// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An unaligned pointer in a heap block keeps its target while a function returns.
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
  free(h->p);
  free(h);
  return 0;
}
