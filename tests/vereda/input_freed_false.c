// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <unistd.h>
int main(void) {
  char *p = malloc(2);
  if (!p)
    return 0;
  free(p);
  read(0, p, 1);
}
