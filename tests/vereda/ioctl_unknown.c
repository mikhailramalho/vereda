// EXPECT: ^VERIFICATION SUCCESSFUL$
// A request of unknown size reads nothing it can check but its first byte
// and leaves a constant alone; the result is -1 or not negative.
#include <assert.h>
#include <sys/ioctl.h>
static const int c = 1;
int main(void) {
  int r = ioctl(0, 0x1234, (int *)&c);
  assert(c == 1 && r >= -1);
}
