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
  unsigned stop = __VERIFIER_nondet_uint();
  if (stop < 16 || stop > 23)
    return 0;
  for (unsigned i = 0; i < 27; ++i) {
    unsigned q = i % 8;
    if (i < stop)
      a[q] = i + 100;
    else
      a[q] = a[q];
    a[20 + 2 * i] = i + 29;
  }
  __VERIFIER_assert(a[j] == 100 + j + (j < stop % 8 ? 16 : 8));
}
