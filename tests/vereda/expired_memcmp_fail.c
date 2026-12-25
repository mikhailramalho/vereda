// RUN: --unwind 10
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// The memcmp reads l after its block.
#include <string.h>
int main(void) {
  char *q, r[9] = "aaaaaaaa";
  {
    char l[9] = "aaaaaaaa";
    q = l;
  }
  return memcmp(q, r, 9);
}
