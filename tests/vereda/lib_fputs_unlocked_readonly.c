// The unlocked alias has the locked model's read-only string argument.
// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
int main(void) {
  char bytes[] = "hello";
  int r = fputs_unlocked(bytes, stdout);
  assert(r == EOF || r >= 0);
  assert(bytes[0] == 'h' && bytes[4] == 'o');
}
