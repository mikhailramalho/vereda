// Interior pointers cannot equal another object's base. One past may do so;
// converting the original one-past address back preserves pointer equality.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void __VERIFIER_assert(int);
int a[2], b[2];

int main(void) {
  __VERIFIER_assert(a + 1 != b);
  __VERIFIER_assert(b + 1 != a);
  int *end = (int *)((uintptr_t)a + sizeof a);
  __VERIFIER_assert(end == a + 2);
  return 0;
}
