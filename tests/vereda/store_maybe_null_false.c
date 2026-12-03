// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 2
// EXPECT: ^FALSE_DEREF$

// The store through the pointer that may be null is still reported.
#include "store_maybe_null.c"
