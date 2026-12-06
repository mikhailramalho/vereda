// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define BYTE_MOVE "mov %b1,%%gs:%0"
#include "asm_percpu_byte_register.c"
