// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1 --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1 --dump-smt-only
// EXPECT: declare-const \|reach#
// EXPECT-NOT: declare-const \|rank#
#include "memtrack_incremental_cycle.c"
