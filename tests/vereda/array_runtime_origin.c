// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

unsigned a[64];
int main(void) {
  unsigned base = __VERIFIER_nondet_uint();
  unsigned skip = __VERIFIER_nondet_uint();
  if (base > 20)
    return 0;
  a[base + 28] = 73;
  for (unsigned i = 0; i < 12; ++i) {
    a[base + i] = i + 1;
    if (i != skip)
      a[base + 31 - i] = 100 + i;
  }
  __VERIFIER_assert(a[base] == 1 && a[base + 11] == 12);
  __VERIFIER_assert(a[base + 28] == (skip == 3 ? 73 : 103));
  __VERIFIER_assert(a[base + 17] == 0);
}
