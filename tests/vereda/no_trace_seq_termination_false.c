// RUN: -m32 --property=termination --unwind 1
// RUN: -m64 --property=termination --unwind 1
// EXPECT: ^VERIFICATION FAILED$
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
volatile int flag = 0;
int main(void) { while (!flag) { }  return 0; }
