// The conservative fflush fallback may affect external state and locale.
// RUN: --unwind 20 -DOP=4
// RUN: --unwind 20 -DOP=5
// RUN: -m32 --unwind 20 -DOP=4
// RUN: -m32 --unwind 20 -DOP=5
// EXPECT: ^VERIFICATION FAILED$
#include "lib_stream_effect_scope.c"
