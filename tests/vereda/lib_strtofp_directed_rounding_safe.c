// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_DOWNWARD -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_DOWNWARD -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_TONEAREST -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_TONEAREST -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_TOWARDZERO -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_TOWARDZERO -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_UPWARD -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=1 -D MODE=FE_UPWARD -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_DOWNWARD -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_DOWNWARD -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_TONEAREST -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_TONEAREST -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_TOWARDZERO -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_TOWARDZERO -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_UPWARD -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=2 -D MODE=FE_UPWARD -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_DOWNWARD -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_DOWNWARD -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_DOWNWARD -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_DOWNWARD -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TONEAREST -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TONEAREST -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TONEAREST -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TONEAREST -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TOWARDZERO -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TOWARDZERO -D NEGATIVE=1
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TOWARDZERO -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_TOWARDZERO -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_UPWARD -D NEGATIVE=0
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_UPWARD -D NEGATIVE=0
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_UPWARD -D NEGATIVE=1
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp -D BUG=3 -D MODE=FE_UPWARD -D NEGATIVE=1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// strtod, strtof and strtold under each rounding mode (strtofp_rounding_cases.h);
// BUG: 1 a decimal rounded in the mode, 2 a negative one, 3 a hex input that overflows.
#define FAIL 0
#include "strtofp_rounding_cases.h"
