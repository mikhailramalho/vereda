// A real violation remains visible through the larger floating-point join.
// RUN:
// RUN: -m32
// RUN: -DSINGLE
// RUN: -DSINGLE -m32
// EXPECT: ^VERIFICATION FAILED$
#define INVERT
#include "floating_join.c"
