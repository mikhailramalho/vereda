// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The second load is at a choice of a + 1 and b whose object and offset choose
// on opposite conditions: every byte of it is still a known byte (#1079).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  __VERIFIER_assert(*p == 0);
}
