// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
int main(void) {
  void *p = __builtin_return_address(0);
  if (p)
    free(p);
}
