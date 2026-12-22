// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Historical callee: __vereda_check_deref
// EXPECT: ^FALSE_DEREF$
#define RETAIN
#include "kinduction_history_replace.c"
