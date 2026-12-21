// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --dump-smt-only
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --dump-smt-only
// EXPECT: declare-const \|rank#
// Callee returns still need the exact graph even during an incremental base walk.
#include "memtrack_graph_repeat_safe.c"
