// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[16];

int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned j = i == 0 ? i : 15 - i;
    if (i == 0)
      a[j] = 50;
    else
      a[j] = j + 16;
    a[15 - j] = 31 - j;
  }
  unsigned j = __VERIFIER_nondet_uint();
  if (j < 16)
    __VERIFIER_assert(a[j] == (j == 0 ? 50 : j + 16));
}
