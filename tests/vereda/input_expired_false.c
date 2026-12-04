// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer
// Lifetime checks must survive removal of the artificial endpoint stores.
#include <unistd.h>
static char *p;
__attribute__((noinline)) static void expire(void) {
  char b[2];
  p = b;
}
int main(void) {
  expire();
  read(0, p, 1);
}
