// RUN: -m32 --property unreach-call --max-k-step 10
// RUN: -m64 --property unreach-call --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
unsigned a[9], b[9];
int main(void) {
  unsigned *p = __VERIFIER_nondet_int() ? a : b;
  for (unsigned i = 1; i < 9; ++i) {
    a[i] = i;
    p[i - 1] = i + 10;
  }
  if (a[2] != 2)
    reach_error();
}
