// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer walks beside a counter.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[100000];
int main(void) {
  for (int i = 0; i < 100000; ++i)
    a[i] = __VERIFIER_nondet_int();
  int m = a[2];
  int *p = a + 2;
  for (int i = 2; i < 100000; ++i, ++p)
    if (*p > m)
      m = *p;
  for (int i = 2; i < 100000; ++i)
    if (a[i] > m)
      reach_error();
}
