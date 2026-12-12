// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <err.h>
#include <stdlib.h>
extern void reach_error(void);
static void h(void) { reach_error(); }
int main(void) { atexit(h); errx(1, "bye"); }
