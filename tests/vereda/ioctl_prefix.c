// EXPECT: ^VERIFICATION SUCCESSFUL$
// A read request makes only its size's bytes nondet: a[1] keeps its value.
#include <assert.h>
#include <sys/ioctl.h>
int main(void) {
  int a[2] = {1, 2};
  if (ioctl(0, _IOR('x', 1, int), a) < -1)
    assert(0);
  assert(a[1] == 2);
}
