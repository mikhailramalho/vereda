// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  struct {
    struct winsize w;
    int after;
  } s = {{1, 2, 3, 4}, 5};
  ioctl(0, TIOCGWINSZ, &s);
  assert(s.after == 5);
}
