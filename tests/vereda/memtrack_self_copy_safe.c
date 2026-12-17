// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction --max-k-step 32
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction --max-k-step 32
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 24 -DFIXED
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 24 -DFIXED
// EXPECT: ^TRUE$
// #1720. Copying each byte back preserves the only link to the second allocation.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; };
struct node *g;
int main(void) {
#ifdef FIXED
  unsigned n = 21;
#else
  unsigned n = __VERIFIER_nondet_uint();
#endif
  g = malloc(sizeof *g);
  if (!g) return 0;
  g->next = malloc(sizeof *g);
  unsigned char *b = (unsigned char *)&g->next;
  for (unsigned i = 0; i < n; i++)
    if (i == 20)
      for (unsigned j = 0; j < sizeof g->next; j++) b[j] = b[j];
  return 0;
}
