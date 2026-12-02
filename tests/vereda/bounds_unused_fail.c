// RUN: --multi-property
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 11
// EXPECT: FAILED +\[main\.heap-array-bounds-violated\.1\]  line 14
// EXPECT: ^VERIFICATION FAILED$
// Reads whose value is unused are still bounds-checked (#675): a[i] and
// p[i] are past the end when i is 4.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[4] = {0}, i = __VERIFIER_nondet_int();
  if (i >= 0 && i <= 4) (void)a[i];
  int *p = malloc(4 * sizeof(int));
  if (p && i >= 0 && i <= 4) {
    int unused = p[i];
  }
  free(p);
  return 0;
}
