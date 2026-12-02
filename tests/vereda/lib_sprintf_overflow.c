// sprintf writes each byte through the buffer, so a text longer than it
// writes past its end. The bounds check of issue #463 catches the
// memcpy inside sprintf that exceeds the destination's size.
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
int main(void) {
  char b[4];
  sprintf(b, "%s", "hello");
  return 0;
}
