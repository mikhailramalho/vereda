// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// A read request of size 0 is taken as one of unknown size: it may write
// all of the object.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  ioctl(0, _IOC(_IOC_READ, 'x', 1, 0), a);
  assert(a[1] == 2);
}
