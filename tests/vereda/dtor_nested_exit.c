// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
static int n;
__attribute__((destructor)) static void d2(void) { reach_error(); }
__attribute__((destructor)) static void d1(void) { if (n++ == 0) exit(0); }
int main(void) { return 0; }
