// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DATARACE$
#define EXPECTED 42
#define WRITE_AFTER_UNLOCK
#include "sc_wait_fields.h"
