// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int __VERIFIER_nondet_int(void);
int main(void) {
  char fa[] = "ab%n", fb[] = "abcd%n";
  char *f = __VERIFIER_nondet_int() ? fa : fb;
  if (__VERIFIER_nondet_int())
    fa[1] = '\0';
  int n = -1;
  int r = printf(f, &n);
  if (r >= 0)
    assert(n == -1 || n == 2 || n == 4);
  return 0;
}
