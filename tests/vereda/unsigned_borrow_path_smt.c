// RUN: -m32 --unwind 1 --dump-smt-only
// RUN: -m64 --unwind 1 --dump-smt-only
// EXPECT: ^\(assert false\)$
// EXPECT-NOT: bvusubo
#include "unsigned_borrow_path.c"
