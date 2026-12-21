// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char *prev = 0;
  int hits = 0;
  while (__VERIFIER_nondet_uint()) {
    char *cur = malloc(1);
    if (!cur)
      break;
    *cur = 'a';
    if (prev) {
      // Unterminated 1-byte allocation: strlen reads out of bounds at byte 1.
      hits += (int)strlen(prev);
    }
    free(prev);
    prev = cur;
  }
  free(prev);
  return hits;
}
