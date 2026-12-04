// EXPECT: ^VERIFICATION SUCCESSFUL$
// A request of the table makes only its size's bytes nondet: a[1] keeps
// its value.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  if (ioctl(0, FIONREAD, a) < -1)
    assert(0);
  assert(a[1] == 2);
}
