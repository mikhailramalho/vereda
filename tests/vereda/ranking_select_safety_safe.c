// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Check the zero-step exclusion as a safety property as well.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  long step = 1;
  for (unsigned outer = 0; outer < 3; ++outer) {
    step = step == 0 ? 1 : step;
    if (step == 0) reach_error();
    step = 0;
  }
  return 0;
}
