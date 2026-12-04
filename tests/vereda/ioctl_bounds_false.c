// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
// TIOCGWINSZ writes an 8-byte struct winsize, past a 4-byte object.
#include <sys/ioctl.h>
int main(void) {
  int n;
  ioctl(0, TIOCGWINSZ, &n);
}
