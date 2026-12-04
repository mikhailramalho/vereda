// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
// A write request reads 8 bytes from a 4-byte object.
#include <sys/ioctl.h>
int main(void) {
  int x = 5;
  ioctl(0, _IOW('x', 1, long long), &x);
}
