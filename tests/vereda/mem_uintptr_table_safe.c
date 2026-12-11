// A symbolic integer table read recovers each stored object base.
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a = 11, b = 22, c = 33, d = 44;
int main(void) {
  uintptr_t tab[4] = {(uintptr_t)&a, (uintptr_t)&b,
                      (uintptr_t)&c, (uintptr_t)&d};
  int v = *(int *)tab[__VERIFIER_nondet_uint() % 4];
  int w = *(int *)tab[__VERIFIER_nondet_uint() % 4];
  if ((v != a && v != b && v != c && v != d) ||
      (w != a && w != b && w != c && w != d)) reach_error();
  tab[0] = (uintptr_t)&d;
  unsigned j = __VERIFIER_nondet_uint() % 4;
  int after = *(int *)tab[j];
  if (after != (j == 1 ? b : (j == 2 ? c : d))) reach_error();
  return 0;
}
