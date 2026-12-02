// RUN: --ub-pointer-check=false
// RUN: --ub-pointer-check=false -m32
// EXPECT: ^VERIFICATION FAILED$
#define INVERT
#include "array_choice_read.c"
