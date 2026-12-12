// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Twelve-byte stride, with a choice followed by an element and field offset.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#ifdef NATIVE
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned call;
  return (CHOICE >> call++) & 1;
}
void reach_error(void) { exit(1); }
#endif
struct S { int a, b, c; };
int main(void) {
  struct S a[4] = {{0,1,2},{3,7,5},{6,9,8},{9,11,10}};
  unsigned j = __VERIFIER_nondet_uint() ? 0 : 1;
  struct S *p = &a[j];
  if ((p + 1)->b != (j == 0 ? 7 : 9)) reach_error();
  unsigned i = __VERIFIER_nondet_uint() & 1;
  p += i;
  if (p->b != (j + i == 0 ? 1 : j + i == 1 ? 7 : 9)) reach_error();
  return 0;
}
