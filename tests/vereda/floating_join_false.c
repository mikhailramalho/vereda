// Violations in either upper-half arm remain visible after the full join.
// RUN:
// RUN: -m32
// RUN: -DSINGLE
// RUN: -DSINGLE -m32
// RUN: -DFAIL_MODE=5
// RUN: -DFAIL_MODE=5 -m32
// RUN: -DSINGLE -DFAIL_MODE=5
// RUN: -DSINGLE -DFAIL_MODE=5 -m32
// EXPECT: ^VERIFICATION FAILED$
#ifndef FAIL_MODE
#define FAIL_MODE 4
#endif
#define INVERT
#include "floating_join.c"
