// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
__attribute__((destructor)) static void d(void) { exit(1); }
int main(void) { return 0; }
