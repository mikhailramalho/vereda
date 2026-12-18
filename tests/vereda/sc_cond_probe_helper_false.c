// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#define EXPECTED_BUSY 0
#define TIMED_HELPER
#include "sc_cond_probe.h"
