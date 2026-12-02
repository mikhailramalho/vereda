// A failing assertion must survive nested array-read folding.
// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
#define INVERT
#include "array_choice_nested_globals.c"
