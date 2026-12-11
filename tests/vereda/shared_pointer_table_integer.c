// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
extern unsigned int __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int a = 11, b[2] = {17, 23};
int main(void) {
  union { int *p[2]; uintptr_t u[2]; } tab;
  tab.p[0] = &a;
  // Integer provenance with a symbolic address: retaining the conversion
  // is necessary to reach both elements of b.
  uintptr_t raw = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(raw == (uintptr_t)&b[0] || raw == (uintptr_t)&b[1]);
  tab.u[1] = raw;
  // Flush both pointer and integer provenance into the shared arrays.
  (void)*(volatile uintptr_t *)&tab.u[__VERIFIER_nondet_uint() % 2u];
  unsigned i = __VERIFIER_nondet_uint() % 2u;
  int v = *(int *)(uintptr_t)tab.p[i];
  if (v == 23) reach_error();
  return 0;
}
