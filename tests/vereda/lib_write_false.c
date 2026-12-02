// write reads the n bytes it is given, so an n larger than the buffer reads
// past it (#719).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <unistd.h>

int main(void) {
  char buf[2] = "a";
  write(1, buf, 10);
  return 0;
}
