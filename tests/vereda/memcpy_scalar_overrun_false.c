// memcpy of 5 bytes out of a 4-byte local int reads one byte past it
// (#752).
// EXPECT: ^  FAILED       \[main\.memcpy-out-of-bounds\.1\]  line 10  dereference failure: memcpy length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

int main(void) {
  int v = 1;
  char out[8];
  memcpy(out, &v, 5);
  return out[0];
}
