// RUN: -m32 --unwind 32
// RUN: -m64 --unwind 32
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$

extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[96];
int main(void) {
  for (unsigned i = 0; i < 27; ++i) {
    unsigned q = i % 8;
    if (__VERIFIER_nondet_uint())
      a[q] = i + 100;
    else
      a[q] = a[q];
    a[20 + 2 * i] = i + 29;
  }
  __VERIFIER_assert(a[0] != 100);
}
