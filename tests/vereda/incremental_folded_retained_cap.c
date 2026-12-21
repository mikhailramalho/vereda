// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 1000001 --folded-term-budget 16
// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1000001 --folded-term-budget 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Storage limits may decline extensions, but ordinary resumption must finish.
extern void reach_error(void);
int main(void) {
  unsigned x = 1;
  for (unsigned i = 0; i < 1000000; ++i)
    x = (x * 33 + i) % 65521;
  if (x != 53003u) reach_error();
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
void reach_error(void) { abort(); }
#endif
