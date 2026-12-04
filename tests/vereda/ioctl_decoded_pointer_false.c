// EXPECT: ^VERIFICATION FAILED$
// A request decoded from its _IOC bits may pass a struct holding a pointer
// the kernel writes through (DRM's): the buffer may change.
#include <assert.h>
#include <sys/ioctl.h>
struct request {
  char *buf;
  int n;
};
int main(void) {
  char buf[4] = {1, 2, 3, 4};
  struct request r = {buf, sizeof buf};
  ioctl(0, _IOWR('x', 1, struct request), &r);
  assert(buf[0] == 1);
}
