// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// The exit from the loop must retain the last matching element.
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
static int *find(int *a, int needle) {
  for (int i = 0; i < 4; ++i)
    if (a[i] == needle)
      return a + i;
  return 0;
}
int main(void) {
  int a[] = {2, 5, 8, 11};
  int *p = find(a, __VERIFIER_nondet_int());
  assert(!p || *p != 11);
}
