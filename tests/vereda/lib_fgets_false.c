// fgets may write up to n bytes, the NUL included, so an n larger than the
// buffer writes past it (#714).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <stdio.h>

int main(void) {
  char buf[14];
  if (fgets(buf, 20, stdin))
    return buf[0];
  return 0;
}
