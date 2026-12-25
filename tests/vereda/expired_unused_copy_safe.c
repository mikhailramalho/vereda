// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each unused copy reads l while its block runs, or no byte after it.
#include <string.h>
int *g;
int main(void) {
  int r;
  for (int i = 0; i < 2; i++) {
    int l = i;
    g = &l;
    memcpy(&r, g, sizeof r);
  }
  memcpy(&r, g, 0);
  return 0;
}
