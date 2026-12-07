// RUN: -m32 --k-induction
// RUN: -m64 --k-induction
// A pre-loop select root feeding an unbounded write loop (#376): the base
// case finds the write past the end of a at i == 8 or 7.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[8];
  char *q = __VERIFIER_nondet_uint() ? a : a + 1;  // pre-loop pointer root
  char *p = q;
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    *p++ = 0;
  return 0;
}
