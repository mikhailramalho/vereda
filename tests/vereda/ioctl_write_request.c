// EXPECT: ^VERIFICATION SUCCESSFUL$
// A write request of the table only reads its argument.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int x = 5;
  struct winsize w = {1, 2, 3, 4};
  ioctl(0, FIONBIO, &x);
  ioctl(0, TIOCSWINSZ, &w);
  assert(x == 5 && w.ws_row == 1 && w.ws_ypixel == 4);
}
