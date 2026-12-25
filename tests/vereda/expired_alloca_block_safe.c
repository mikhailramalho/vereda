// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Memory from alloca lives until its function returns, past the block that asked for it.
#include <alloca.h>
int main(void) {
  int *q;
  for (int i = 0; i < 2; i++) {
    int *p = alloca(sizeof *p);
    *p = i;
    if (i)
      *p += *q;
    q = p;
  }
  return *q - 1;
}
