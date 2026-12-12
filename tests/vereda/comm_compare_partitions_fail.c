// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Different havocked arguments must retain independent byte values.
#define DIFFERENT
#include "comm_compare_partitions.c"
