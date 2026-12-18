// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: mutex probe may observe repeated lock reacquisition$
#define EXPECTED_BUSY EBUSY
#define TIMED_HELPER
#include "sc_cond_probe.h"
