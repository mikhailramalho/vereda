// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-step 1 --max-k-step 4
// EXPECT: ^FALSE_MEMTRACK$
// The last exit frees p; earlier exits lose it.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *p = malloc(sizeof *p);
  if (!p) return 0;
  for (int i = 0; i < 3; ++i) {
    if (__VERIFIER_nondet_int() || i == 2) {
      if (i == 2) {
        free(p);
        p = 0;
      } else {
        p = 0;
      }
      exit(0);
    }
  }
  return 0;
}
