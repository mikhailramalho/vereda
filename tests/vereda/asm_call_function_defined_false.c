// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
void reach_error(void) { abort(); }
void setup(void) { __asm__(".text\n.globl myfunc\nmyfunc:\n call reach_error\n ret\n"); }
void myfunc(void);
int main(void) { myfunc(); return 0; }
