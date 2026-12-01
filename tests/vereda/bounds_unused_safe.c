// RUN: --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: bounds violated
// Unused reads inside their objects (#675): i is at most 3.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[4] = {0}, i = __VERIFIER_nondet_int();
  if (i >= 0 && i <= 3) (void)a[i];
  int *p = malloc(4 * sizeof(int));
  if (p && i >= 0 && i <= 3) {
    int unused = p[i];
  }
  free(p);
  return 0;
}
