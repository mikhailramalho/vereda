// RUN: -m32 --unwind 10
// RUN: -m64 --unwind 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The stride is 12 at -m32 and 16 at -m64 because long long alignment changes.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { long long a; int b; };
struct S a[3] = { {1, 2}, {3, 4}, {5, 6} };
int main(void) {
  unsigned i = __VERIFIER_nondet_uint() % 3;
  __VERIFIER_assert(a[i].a == 2*i+1);
  __VERIFIER_assert(a[i].b == 2*i+2);
  return 0;
}
