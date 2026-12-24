// RUN: -m32 --unwind 22
// RUN: -m64 --unwind 22
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[64];
int main(void) {
  unsigned skip = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 20; ++i) {
    if (i < 18)
      a[38] = 17;
    if (i != skip)
      a[2 * i] = i;
  }
  __VERIFIER_assert(a[38] != 17);
}
