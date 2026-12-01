// RUN: --ub-pointer-check=false
// RUN: --ub-pointer-check=false -m32
// RUN: --ub-pointer-check=false -DWIDTH=64
// RUN: --ub-pointer-check=false -DWIDTH=64 -m32
// EXPECT: ^VERIFICATION FAILED$
#define INVERT
#include "array_choice_word.c"
