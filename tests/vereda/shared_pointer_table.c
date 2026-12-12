// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern unsigned int __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a = 11, b = 17;
// Expand to constant stores, matching tables filled in main rather than
// a copy from a compiler-generated constant initializer.
#define S1(i) tab.p[i] = &a;
#define S2(i) S1(i) S1((i) + 1)
#define S4(i) S2(i) S2((i) + 2)
#define S8(i) S4(i) S4((i) + 4)
#define S16(i) S8(i) S8((i) + 8)
#define S32(i) S16(i) S16((i) + 16)
#define S64(i) S32(i) S32((i) + 32)
#define S128(i) S64(i) S64((i) + 64)
#define S256(i) S128(i) S128((i) + 128)
int main(void) {
  union { int *p[256]; uintptr_t u[256]; } tab;
  S256(0)
  tab.p[255] = &b;
  // An integer load flushes the table into arrays first.
  (void)*(volatile uintptr_t *)&tab.u[__VERIFIER_nondet_uint() % 256u];
  unsigned i = __VERIFIER_nondet_uint() % 256u;
  int v = *(int *)(uintptr_t)tab.p[i];
  if (!(v == 11 || v == 17)) reach_error();
  return 0;
}
