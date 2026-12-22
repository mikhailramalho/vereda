// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#define BAD
#include "struct_fields_copy_gaps.c"
