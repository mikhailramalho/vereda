// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A cast the program writes may truncate (C17 6.3.1.3p3, clang wraps): the index is 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  long long i = __VERIFIER_nondet_uint() ? 0x100000001LL : 0;
  int t = i;
  __VERIFIER_assert(a[(int)i] == 5 && a[t] == 5);
}
