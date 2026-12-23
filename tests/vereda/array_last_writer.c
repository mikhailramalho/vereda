// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[24];

int main(void) {
  unsigned j = __VERIFIER_nondet_uint();
  if (j >= 8)
    return 0;
  a[3 * j + 1] = 91;
  for (unsigned i = 0; i < 8; ++i) {
    a[3 * i] = i == 2 ? 45 : i;
    a[3 * i + 1] = a[3 * i + 1];
    a[3 * i + 2] = 4;
  }
  __VERIFIER_assert(a[3 * j] == (j == 2 ? 45 : j));
  __VERIFIER_assert(a[3 * j + 1] == 91 && a[3 * j + 2] == 4);
}
