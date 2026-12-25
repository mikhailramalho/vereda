// RUN: --unwind 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The memory functions access l while its block runs.
#include <string.h>
int main(void) {
  char r[9] = "aaaaaaaa";
  {
    char l[9] = "aaaaaaaa", *q = l;
    if (memcmp(q, r, 9) || !memchr(q, 'a', 9))
      return 1;
    memcpy(r, q, 9);
    memset(q, 0, 9);
  }
  return r[8];
}
