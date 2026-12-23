// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[40];
int main(void) {
  unsigned skip = __VERIFIER_nondet_uint();
  a[31] = 13;
  for (unsigned i = 0; i < 10; ++i) {
    a[2*i+1] = i+1;
    if (i != skip)
      a[31-2*i] = 100+i;
  }
  __VERIFIER_assert(a[31] == (skip == 0 ? 13 : 100));
  __VERIFIER_assert(a[13] == (skip == 9 ? 7 : 109));
  __VERIFIER_assert(a[19] == 10);
  __VERIFIER_assert(a[15] == (skip == 8 ? 8 : 108));
}
