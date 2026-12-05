// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile unsigned sink;
int main(void) {
  unsigned u = __VERIFIER_nondet_uint(), v = __VERIFIER_nondet_uint(), r;
  if (__VERIFIER_nondet_uint() & 1)
    __VERIFIER_assume(v <= u);
  int borrow = __builtin_sub_overflow(u, v, &r);
  sink = r;
  __VERIFIER_assert(!borrow);
}
