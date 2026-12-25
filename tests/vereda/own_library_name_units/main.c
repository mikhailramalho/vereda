// strlen and abs are defined in the other unit; this one only declares them.
// RUN: --incremental-bmc
// FILES: helper.c
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  assert(strlen("ab") == 7 && abs(-3) == 8);
  return 0;
}
