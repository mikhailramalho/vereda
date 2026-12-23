// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[32];
int main(void) {
  unsigned skip = __VERIFIER_nondet_uint();
  a[5] = 71;
  for (unsigned i = 0; i < 10; ++i) {
    a[2*i+1] = i+1;
    if (i != skip)
      a[3*i+2] = 100+i;
    if (i == 2)
      a[2*i+1] = 19;
    if (i != 2)
      a[2*i+1] = 50+i;
  }
  __VERIFIER_assert(a[5] == 19);
  __VERIFIER_assert(a[7] == 53);
  __VERIFIER_assert(a[8] == (skip == 2 ? 0 : 102));
  __VERIFIER_assert(a[23] == (skip == 7 ? 0 : 107));
  __VERIFIER_assert(a[22] == 0);
}
