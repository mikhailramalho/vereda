// RUN: --unwind 2
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// The memset writes l after its block.
#include <string.h>
int main(void) {
  char *q;
  {
    char l[64];
    q = l;
  }
  memset(q, 0, 64);
  return 0;
}
