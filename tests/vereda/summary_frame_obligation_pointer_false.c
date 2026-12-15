// RUN: -m32 --unwind 14 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 14 --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
#define FRAME_POINTER_NEIGHBOUR
#include "summary_frame_obligation.h"
