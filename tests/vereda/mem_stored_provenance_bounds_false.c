// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// A target recovered from an array still needs its bounds check.
#define INDEX 2
#include "mem_stored_provenance_bounds.c"
