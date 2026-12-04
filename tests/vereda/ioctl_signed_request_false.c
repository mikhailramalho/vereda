// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
// An int request with bit 31 set widens with its sign; the kernel's cmd is
// its low 32 bits, an _IOR of 16 bytes.
#include <sys/ioctl.h>
int main(void) {
  int a[2];
  int req = (int)_IOR('x', 1, int[4]);
  ioctl(0, req, a);
}
