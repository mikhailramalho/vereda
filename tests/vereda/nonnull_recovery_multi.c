// RUN: --multi-property --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.null-pointer-dereference\.
// EXPECT: FAILED +\[main.assertion\.
#include "nonnull_recovery_prefix.c"
