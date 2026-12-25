// The false twin of own_library_name_units: the library's results do not hold.
// RUN: --incremental-bmc
// FILES: helper.c
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  assert(strlen("ab") == 2 && abs(-3) == 3);
  return 0;
}
