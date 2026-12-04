// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: invalidated dynamic object
#include <stdlib.h>
#include <sys/ioctl.h>
int main(void) {
  int *p = malloc(sizeof *p);
  if (!p)
    return 0;
  free(p);
  ioctl(0, FIONREAD, p);
}
