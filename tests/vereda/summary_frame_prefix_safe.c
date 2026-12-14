// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The loop reads the same array outside the entire written prefix.
#include "kinduction_havoc_elements_safe.c"
