// RUN: --unwind 20 -DOP=0
// RUN: -m32 --unwind 20 -DOP=2
// EXPECT: ^VERIFICATION FAILED$
#define END_FAIL
#include "lib_stream_effect_scope.c"
