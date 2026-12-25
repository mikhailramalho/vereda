// RUN: --unwind 10
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// The memchr reads l after its block.
#include <string.h>
int main(void) {
  char *q;
  {
    char l[4] = "abc";
    q = l;
  }
  return memchr(q, 'a', 4) == 0;
}
