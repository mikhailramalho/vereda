// Locked fflush, including NULL, retains reachable user-buffer writes.
// RUN: --unwind 5
// RUN: -m32 --unwind 5
// RUN: --unwind 5 -DFLUSH_ALL=1
// RUN: -m32 --unwind 5 -DFLUSH_ALL=1
// EXPECT: ^VERIFICATION FAILED$
#define LOCKED
#include "lib_fflush_unlocked_reachable_fail.c"
