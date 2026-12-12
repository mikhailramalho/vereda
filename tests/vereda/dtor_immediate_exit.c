// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
__attribute__((destructor)) static void fini(void) { reach_error(); }
int main(void) { _Exit(0); }
