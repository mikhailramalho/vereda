// RUN: --unwind 2
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// Nothing uses the copy, but it still reads l after its block (C17 6.2.4p2).
#include <string.h>
int *g;
int main(void) {
  int r;
  {
    int l = 1;
    g = &l;
  }
  memcpy(&r, g, sizeof r);
  return 0;
}
