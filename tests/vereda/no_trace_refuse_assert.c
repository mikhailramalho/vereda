// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION FAILED$
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
volatile int flag, trace, other;
int main(void) { unsigned local = 0; while (!flag) { if (other) reach_error(); } return (int)(local & 1); }
