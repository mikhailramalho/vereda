// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: write access to const object
#include <sys/ioctl.h>
static const int n = 1;
int main(void) {
  ioctl(0, FIONREAD, (int *)&n);
}
