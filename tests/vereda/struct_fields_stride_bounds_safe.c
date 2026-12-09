// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
struct entry { unsigned first; unsigned second; unsigned third; };
int main(void) {
  struct entry a[8];
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 8);
  a[i].first = 17;
  __VERIFIER_assert(a[i].first == 17);
}
