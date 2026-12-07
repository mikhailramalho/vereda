// RUN: -m32 
// RUN: -m32 --ub-pointer-check
// RUN: -m64 
// RUN: -m64 --ub-pointer-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: memory-leak
// Neither the defaults nor the pointer flag enable a leak check.
#include <stdlib.h>
int main(void) { void *p = malloc(4); return p == 0; }
