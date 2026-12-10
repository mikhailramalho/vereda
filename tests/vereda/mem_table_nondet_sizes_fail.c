// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated: heap object
// Updates through a pointer read from a table at a nondet index, to heap
// objects of two sizes: the even ones have no second element.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int *t[4];
int main(void) {
  for (int i = 0; i < 4; i++) {
    t[i] = malloc((i & 1 ? 2 : 1) * sizeof(int));
    if (!t[i])
      return 0;
    t[i][0] = 0;
    if (i & 1)
      t[i][1] = 0;
  }
  for (int m = 0; m < 3; m++) {
    unsigned i = __VERIFIER_nondet_uint();
    if (i >= 4)
      return 0;
    t[i][0]++;
    t[i][1]++;
  }
  return 0;
}
