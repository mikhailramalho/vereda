// RUN: -m32 --unwind 1 --property-file %S/properties/unreach-call.prp --dump-smt-only
// RUN: -m64 --unwind 1 --property-file %S/properties/unreach-call.prp --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include "unsigned_complement_add_safe.c"
