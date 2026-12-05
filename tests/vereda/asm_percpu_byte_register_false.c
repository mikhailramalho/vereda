// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#define EXPECTED_LOW_BYTE 0x12
#include "asm_percpu_byte_register.c"
