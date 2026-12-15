// The writes of sscanf's conversions get a store's checks, which a correct
// call passes: each fits its object, including the characters and
// terminator of an unbounded %s (#718).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
extern void __VERIFIER_assert(int);

int main(void) {
  int a = 0, n = 0;
  short h = 0;
  char w[6], s[2];
  int *p = malloc(sizeof *p);
  if (!p)
    return 0;
  int r = sscanf("12 hello 3 x", "%d %5s %hd %s%n", p, w, &h, s, &n);
  __VERIFIER_assert(r >= -1 && r <= 4);
  free(p);
  r = sscanf("7", "%d", &a);
  __VERIFIER_assert(r >= -1 && r <= 1);
  return 0;
}
