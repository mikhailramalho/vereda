// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
#include <sys/ioctl.h>
int main(void) {
  ioctl(0, 0x1234, (void *)0);
}
