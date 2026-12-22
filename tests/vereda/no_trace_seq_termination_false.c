// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
volatile int flag = 0;
int main(void) { while (!flag) { }  return 0; }
