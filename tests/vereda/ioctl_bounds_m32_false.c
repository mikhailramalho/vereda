// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
// _IOR's size bits: 16 bytes written into an 8-byte object.
#include <sys/ioctl.h>
int main(void) {
  int a[2];
  ioctl(0, _IOR('x', 1, int[4]), a);
}
