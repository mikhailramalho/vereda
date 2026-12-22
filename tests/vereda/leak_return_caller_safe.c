// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 65
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 65
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
static __attribute__((noinline)) void callee(void) {
  volatile unsigned local = 42;
  (void)local;
}
int main(void) {
  void *volatile p = malloc(4);
  callee();
  free(p);
}
