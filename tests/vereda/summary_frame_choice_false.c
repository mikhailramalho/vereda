// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// RUN: -m64
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The written object is a choice whose sides are choices again, so no
// answer about the outer choice gives one object: the frame proof does not
// ask the solver for one and the loop is unrolled. Only p == a writes a.
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[12], b[12], c[12], d[12];
__attribute__((noinline)) void set(unsigned *p, unsigned i) { p[i] = i; }
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  unsigned *p = x ? (y ? a : b) : (y ? c : d);
  for (unsigned i = 0; i < 12; ++i)
    set(p, i);
  __VERIFIER_assert(a[11] == 11);
}
