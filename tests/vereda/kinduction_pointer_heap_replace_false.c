// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  if (!a || !b)
    return 0;
  *a = *b = 1;
  int *p = a;
  for (unsigned i = 0; i < 14; ++i) {
    if (i == 2) {
      free(b);
      b = malloc(sizeof *b);
      if (!b)
        return 0;
      *b = 2;
    }
    p = __VERIFIER_nondet_int() ? a : b;
    if (i == 4 && *p != 1)
      reach_error();
  }
}
