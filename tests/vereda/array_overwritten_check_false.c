// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT-NOT: unwinding assertion loop
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[64];
int main(void) {
  for (unsigned i = 0; i < 12; ++i) {
    a[2*i] = i;
    __VERIFIER_assert(i != 7);
    if (i > 1)
      a[2*i] = 0;
    a[3*i+1] = 1;
  }
}
