// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Recovering stored provenance must preserve valid accesses as well.
#ifndef INDEX
#define INDEX 1
#endif
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  int a[2] = {1, 42}, b[2] = {2, 42};
  int *slots[2] = {a, b};
  unsigned i = __VERIFIER_nondet_uint() & 1;
  slots[i] = (__VERIFIER_nondet_uint() & 1) ? a : b;
  int *p = slots[__VERIFIER_nondet_uint() & 1];
  volatile int sink = p[INDEX];
  return 0;
}
