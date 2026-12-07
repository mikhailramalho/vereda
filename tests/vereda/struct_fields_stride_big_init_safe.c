// RUN: -m32 --unwind 10
// RUN: -m64 --unwind 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A 2008-byte null element must initialise the field columns as well as the backing.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int x; char buf[2000]; int y; };
struct S a[3] = { {1, {0}, 2}, {0}, {3, {0}, 4} };
int main(void) {
  unsigned i = __VERIFIER_nondet_uint() % 3;
  __VERIFIER_assert(a[i].x == (i == 0 ? 1 : i == 1 ? 0 : 3));
  __VERIFIER_assert(a[1].y == 0);
  return 0;
}
