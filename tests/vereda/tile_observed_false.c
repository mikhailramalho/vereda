// RUN: -m32 --unwind 11
// RUN: -m64 --unwind 11
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
unsigned a[20];
int main(void) {
  a[1] = 7;
  for (unsigned i = 0; i < 10; ++i) {
    unsigned v = a[2*i+1];
    a[2*i+1] = v;
    a[2*i] = v;
  }
  __VERIFIER_assert(a[0] == 0);
}
