// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
static void h(void) { reach_error(); }
__attribute__((destructor)) static void d(void) { atexit(h); exit(0); }
int main(void) { return 0; }
