// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[96];
int main(void) {
  unsigned j = __VERIFIER_nondet_uint();
  if (j >= 8)
    return 0;

  for (unsigned i = 0; i < 27; ++i) {
    unsigned q = 3 * i % 8;
    a[q] = i + 100;
    a[20 + 2 * i] = i + 29;
  }
  __VERIFIER_assert(a[3 * j % 8] == 100 + j + (j < 3 ? 24 : 16));
}
