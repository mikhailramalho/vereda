// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both loops read the even elements.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int a[100001];

int main(void) {
  for (int i = 0; i < 100001; ++i)
    a[i] = __VERIFIER_nondet_int();
  int m = a[0];
  for (int i = 0; i < 50000; ++i)
    if (a[2 * i] > m)
      m = a[2 * i];
  for (int i = 0; i < 50000; ++i)
    if (a[2 * i] > m)
      reach_error();
}
