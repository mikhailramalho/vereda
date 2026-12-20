// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
char a[4], b[4];
void reach_error(void) { __builtin_abort(); }
int main(void) { if ((uintptr_t)b >= (uintptr_t)a && (uintptr_t)b < (uintptr_t)(a + 4)) reach_error(); return 0; }
