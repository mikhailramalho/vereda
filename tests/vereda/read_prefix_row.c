// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The elements are a row of a matrix.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[3][100000];
int main(void) {
  for (int i = 0; i < 100000; ++i)
    a[1][i] = __VERIFIER_nondet_int();
  int m = a[1][0];
  for (int i = 0; i < 100000; ++i)
    if (a[1][i] > m)
      m = a[1][i];
  for (int i = 0; i < 100000; ++i)
    if (a[1][i] > m)
      reach_error();
}
