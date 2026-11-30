// RUN: -m64 --unwind 3 --no-unwinding-assertions
// RUN: -m32 --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Nested pointer choices must retain every private array as a read candidate.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned char a[2], b[2], c[2];
  unsigned i = __VERIFIER_nondet_uchar() & 1;
  unsigned g = __VERIFIER_nondet_uchar() & 1;
  unsigned h = __VERIFIER_nondet_uchar() & 1;
  for (unsigned j = 0; j < 2; ++j) {
    a[j] = __VERIFIER_nondet_uchar() & 3;
    b[j] = __VERIFIER_nondet_uchar() & 3;
    c[j] = __VERIFIER_nondet_uchar() & 3;
  }
  unsigned char *p = g ? a : h ? b : c;
  __VERIFIER_assert(p[i] <= 3);
  p[i] = 2;
  __VERIFIER_assert(p[i] == 2);
  __VERIFIER_assert(a[i] <= 3 && b[i] <= 3 && c[i] <= 3);
}
