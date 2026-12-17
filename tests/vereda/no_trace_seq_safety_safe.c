// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
volatile int flag = 0;
int main(void) { while (!flag) { } if (flag) reach_error(); return 0; }
