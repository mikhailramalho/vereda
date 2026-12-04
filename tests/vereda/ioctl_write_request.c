// EXPECT: ^VERIFICATION SUCCESSFUL$
// A write request (and TIOCSWINSZ) only reads its argument.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int x = 5;
  struct winsize w = {1, 2, 3, 4};
  ioctl(0, _IOW('x', 1, int), &x);
  ioctl(0, TIOCSWINSZ, &w);
  assert(x == 5 && w.ws_row == 1 && w.ws_ypixel == 4);
}
