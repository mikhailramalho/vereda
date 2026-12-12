// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
__attribute__((destructor)) static void d(void) { exit(1); }
int main(void) { return 0; }
