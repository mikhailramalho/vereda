// RUN: -m32 --k-induction --property=valid-memsafety --force-malloc-success
// RUN: -m64 --k-induction --property=valid-memsafety --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Replaying memtrack input
// EXPECT: ^TRUE$
// Every list is consumed. The full input domain must be covered.
#include "cleanup_join_safe.c"
