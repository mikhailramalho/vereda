// RUN: --property=termination --unwind 20
// RUN: --property=termination --unwind 20 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: VERIFICATION UNKNOWN
#include <stdio.h>

static void callback(void) {}
void (*volatile retained_callback)(void) = callback;

int main(void) {
  char buffer[8];
  sprintf(buffer, "%lc", L'A');
  return buffer[0] != 'A';
}
