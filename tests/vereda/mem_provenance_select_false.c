// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#define INVERT
#include "mem_provenance_select.c"
