// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[3] = {1, 2, 3};
  ioctl(0, _IOWR('x', 1, int[2]), a);
  assert(a[2] == 3);
}
