// EXPECT: ^VERIFICATION FAILED$
// A request of unknown size may write all of the object, as before.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  ioctl(0, 0x1234, a);
  assert(a[1] == 2);
}
