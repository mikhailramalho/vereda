// RUN: -m32 --unwind 1 --dump-smt-only
// RUN: -m64 --unwind 1 --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include "relational_sign_safe.c"
