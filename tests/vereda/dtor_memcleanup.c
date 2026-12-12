// RUN: -m32 --k-induction --property=valid-memcleanup
// RUN: -m64 --k-induction --property=valid-memcleanup
// RUN: -m32 --property=valid-memsafety
// RUN: -m64 --property=valid-memsafety
// RUN: -m32 --property=valid-memcleanup
// RUN: -m64 --property=valid-memcleanup
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
static void *p;
__attribute__((destructor)) static void fini(void) { free(p); }
int main(void) { p = malloc(4); return 0; }
