// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct entry { unsigned first, second, third; };
int main(void) {
  unsigned n = (__VERIFIER_nondet_uint() & 15) + 1;
  struct entry a[n];
  for (unsigned i = 0; i < n; ++i) a[i].first = 42;
  unsigned i = __VERIFIER_nondet_uint() % n;
  __VERIFIER_assert(a[i].first == 42);
}
