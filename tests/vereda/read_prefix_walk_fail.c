// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The pointer starts after a[1], which can be above the maximum.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int a[100001];

int main(void) {
  for (int i = 0; i < 100001; ++i)
    a[i] = __VERIFIER_nondet_int();
  int m = a[2];
  for (int *p = a + 2; p != a + 100001; ++p)
    if (*p > m)
      m = *p;
  for (int i = 1; i < 100001; ++i)
    if (a[i] > m)
      reach_error();
}
