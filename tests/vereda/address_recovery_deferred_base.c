// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern unsigned int __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
void reach_error(void) { __builtin_abort(); }
char a[4], b[4], c[4];
uintptr_t s1, s2, s3;
static void hit(uintptr_t t) {
  uintptr_t hi = __VERIFIER_nondet_uint(), lo = __VERIFIER_nondet_uint();
  __VERIFIER_assume(hi == (t >> 16));
  __VERIFIER_assume(lo == (t & 0xffffu));
  *(char *)((hi << 16) | lo) = 7;
}
int main(void) {
  s1 = (uintptr_t)c;
  s2 = (uintptr_t)b;
  s3 = (uintptr_t)a;
  hit((uintptr_t)&s1);
  if ((s1 & 0xff) != 7) reach_error();
  return 0;
}
