// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
// TCGETS writes a struct termios through its argument (#720).
#include <sys/ioctl.h>
int main(void) {
  int *p = 0;
  ioctl(0, TCGETS, p);
}
