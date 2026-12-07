// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct entry { unsigned first, second, third; };
int main(void) {
  struct entry a[16];
  for (unsigned i = 0; i < 16; ++i) {
    a[i].first = i;
    a[i].second = 2 * i;
  }
  unsigned n = (__VERIFIER_nondet_uint() & 15) + 1;
  unsigned i = __VERIFIER_nondet_uint() % n;
  a[i].first = 42;
  __VERIFIER_assert(a[i].second == 2 * i);
  __VERIFIER_assert(a[i].first == 42);
}
