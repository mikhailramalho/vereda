// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 65
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 65
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
static __attribute__((noinline)) void lose(void) {
  void *volatile local = malloc(4);
  (void)local;
}
int main(void) { lose(); }
