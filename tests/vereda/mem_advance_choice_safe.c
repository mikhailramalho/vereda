// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An offset applied after choosing an object must preserve both arms.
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
int main(void) {
  int a[4] = {1, 7, 9, 11}, b[4] = {2, 7, 9, 11};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  if (*(p + 1) != 7) reach_error();
  unsigned i = (__VERIFIER_nondet_uint() & 1) + 1;
  p += i;
  if (*p != (i == 1 ? 7 : 9)) reach_error();
  return 0;
}
