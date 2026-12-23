// RUN: -m32 --k-induction --property=valid-memsafety --force-malloc-success
// RUN: -m64 --k-induction --property=valid-memsafety --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Replaying memtrack input
// EXPECT: ^TRUE$
// Every list is consumed. Clean private executions leave the symbolic proof necessary.
#include "cleanup_join_safe.c"
