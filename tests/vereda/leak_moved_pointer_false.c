// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// A declared pointer moved by a symbolic distance. One past the end is outside, as LeakSanitizer has it (#2562).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
char *g;

int main(void) {
  int n = __VERIFIER_nondet_int();
  g = malloc(8);
  if (g && n >= 0 && n <= 8)
    g += n;
  return 0;
}
