// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
void reach_error(void) { abort(); }
__attribute__((section(".text"))) const unsigned char thunk[] = {0xff, 0xd0, 0xc3};
int main(void) { __asm__ volatile("call thunk" :: "a"(reach_error)); return 0; }
