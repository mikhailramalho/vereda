// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// A symbolic scalar write can erase a heap edge on only one branch.
// Distinct index expressions may alias; only the final bytes are roots.
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
static int **holder;
int main(void) {
  int n = __VERIFIER_nondet_int();
  int m = __VERIFIER_nondet_int();
  if (n < 0 || n >= 4 || m < 0 || m >= 4) return 0;
  holder = calloc(4, sizeof *holder);
  if (!holder) return 0;
  holder[n] = malloc(sizeof(int));
  for (unsigned i = 0; i < 8; ++i) {
    if (__VERIFIER_nondet_int()) {
      free(holder[m]);
      memset(&holder[m], 0, sizeof holder[m]);
    }
  }
  return 0;
}
