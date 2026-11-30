// RUN: -m64 --unwind 6 --no-unwinding-assertions
// RUN: -m32 --unwind 6 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer chosen again on each iteration must keep every array it may name
// as a read candidate (#613).
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned char a[2] = {1, 1}, b[2] = {1, 1}, c[2] = {1, 1}, d[2] = {1, 1};
  unsigned char *p = a;
  for (int n = 0; n < 4; ++n) {
    unsigned g = __VERIFIER_nondet_uchar() & 1, i = __VERIFIER_nondet_uchar() & 1;
    p = g ? p : n == 0 ? b : n == 1 ? c : d;
    __VERIFIER_assert(p[i] == 1);
    p[i] = 1;
  }
}
