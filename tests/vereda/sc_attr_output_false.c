// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The attribute output and global handle are different shared call operands.
#define EXPECT_BAD 1
#include "sc_attr_output.h"
