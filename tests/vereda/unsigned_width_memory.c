// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A callee reads whole words whose byte stores give global leading zeros.

extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
union Word { unsigned word; unsigned char bytes[4]; };
__attribute__((noinline)) static unsigned load(volatile unsigned *p) { return *p; }
int main(void) {
  union Word x = {0}, y = {0};
  x.bytes[0] = __VERIFIER_nondet_uchar();
  y.bytes[0] = __VERIFIER_nondet_uchar();
  unsigned a = load(&x.word), b = load(&y.word);
  __VERIFIER_assume(b != 0);
  __VERIFIER_assert(a * b != 65535u);
  __VERIFIER_assert(a / b != 257u);
  __VERIFIER_assert(a % b != 257u);
}
