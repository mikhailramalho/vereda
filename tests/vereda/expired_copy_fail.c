// RUN: --unwind 2
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// A copy whose result is used reads l after its block.
#include <string.h>
int main(void) {
  char *q, r[64];
  {
    char l[64];
    memset(l, 1, sizeof l);
    q = l;
  }
  memcpy(r, q, sizeof r);
  return r[3] - 1;
}
