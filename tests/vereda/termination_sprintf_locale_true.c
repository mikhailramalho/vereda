// RUN: --unwind 20 --termination --prune-const-writes
// RUN: --unwind 20 -m32 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION UNKNOWN
#include <stdio.h>

static void callback(void) {}
void (*volatile retained_callback)(void) = callback;

int main(void) {
  char buffer[8];
  sprintf(buffer, "%lc", L'A');
  return buffer[0] != 'A';
}
