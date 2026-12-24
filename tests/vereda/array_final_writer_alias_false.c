// RUN: -m32 --unwind 22
// RUN: -m64 --unwind 22
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[64], b[64];
int main(void) {
  unsigned *p = __VERIFIER_nondet_uint() ? a : b;
  for (unsigned i = 0; i < 20; ++i) {
    if (i == 2)
      __VERIFIER_assert(p[38] != 17);
    a[38] = 17;
    a[2 * i] = i;
  }
}
