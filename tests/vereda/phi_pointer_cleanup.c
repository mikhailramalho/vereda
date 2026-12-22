// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A return from the loop and the loop exit join at a cleanup switch.
// The early return still carries the selected pointer.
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
  int needle = __VERIFIER_nondet_int();
  int *p = find(a, needle);
  if (p)
    assert(*p == needle);
  else
    assert(needle != 2 && needle != 5 && needle != 8 && needle != 11);
}
