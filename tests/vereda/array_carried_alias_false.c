// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static unsigned a[12], b[12];
int main(void) {
  unsigned *p = __VERIFIER_nondet_int() ? a : b;
  for (unsigned i = 1; i < 12; ++i)
    a[i] = a[i - 1] + 1 + p[3];
  if (a[11] != 11)
    reach_error();
}
