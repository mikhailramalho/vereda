// RUN: -m32 --unwind 17
// RUN: -m64 --unwind 17
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
unsigned a[32], b[32];
int main(void) {
  unsigned *p = __VERIFIER_nondet_int() ? a : b;
  for (unsigned i = 0; i < 16; ++i) {
    a[2 * i] = 3;
    a[2 * i + 1] = i ? p[2 * i - 2] : 0;
  }
  __VERIFIER_assert(a[31] == 0);
}
