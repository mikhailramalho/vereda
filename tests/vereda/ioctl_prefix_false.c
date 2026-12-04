// EXPECT: ^VERIFICATION FAILED$
// The bytes a read request of the table writes are nondet.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  ioctl(0, FIONREAD, a);
  assert(a[0] == 1);
}
