// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// Only one choice of q feeds back a previous element through the
// guard. On the first iteration all entries of both arrays are zero.
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[12], b[12];
__attribute__((noinline)) void update(unsigned *p, unsigned *q, unsigned i) {
  p[i] = i && q[i - 1] ? 2 : 1;
}
int main(void) {
  unsigned *q = __VERIFIER_nondet_uint() ? a : b;
  for (unsigned i = 0; i < 12; ++i)
    update(a, q, i);
  __VERIFIER_assert(a[11] == 1);
}
