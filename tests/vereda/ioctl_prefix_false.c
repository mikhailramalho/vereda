// EXPECT: ^VERIFICATION FAILED$
// The bytes a read request writes are nondet.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  ioctl(0, _IOR('x', 1, int), a);
  assert(a[0] == 1);
}
