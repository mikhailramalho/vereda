// RUN: -m32 -DINDIRECT_EXIT --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DINDIRECT_EXIT --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
__attribute__((destructor)) static void fini(void) { reach_error(); }
int main(void) {
#ifdef INDIRECT_EXIT
  void (*volatile finish)(int) = exit;
  finish(0);
#else
  exit(0);
#endif
}
