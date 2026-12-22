// RUN: --error-call stop --error-label ERROR --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: error label
// A configured sink and an error label are independent of proof eligibility.
#include <stdlib.h>

void stop(void) {}
int main(void) {
  goto ERROR;
ERROR:
  abort();
}
