// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
char a[4], b[4];
void reach_error(void) { __builtin_abort(); }
// Plain -O0 -fno-common native build witnesses adjacency; ASan redzones separate globals.
int main(void) { if ((uintptr_t)(a + 4) == (uintptr_t)b) reach_error(); return 0; }
