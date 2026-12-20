// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 1
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 1
// RUN: -m32 -DOVERWRITE --property-file %S/properties/termination.prp --max-k-step 1
// RUN: -m64 -DOVERWRITE --property-file %S/properties/termination.prp --max-k-step 1
// EXPECT: ^TRUE$
// Unit-stride accesses terminate under the in-bounds premise even without
// an installed sentinel, or when an alias overwrites the installed byte.
#include "ranking_zero_scan_refuse.c"
