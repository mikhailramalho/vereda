// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 4 --incremental-solver --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 4 --incremental-solver --dump-smt-only
// EXPECT: declare-const \|reach#
// EXPECT: declare-const \|rank#
#include "memtrack_incremental_cycle.c"
