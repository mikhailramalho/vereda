// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The call can write x through p only when it receives the address of x.
extern void external(int **);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = 42;
  unsigned a = __VERIFIER_nondet_uint();
  unsigned b = __VERIFIER_nondet_uint();
  int take = a * a + b * b + a * b + 3 * a + 5 * b + 7 == 31;
  int *p = take ? &x : 0;
  external(&p);
  if (!take)
    __VERIFIER_assert(x == 42);
}
