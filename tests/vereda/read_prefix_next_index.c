// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The later code reads one element past an arbitrary index.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[100001];
int main(void) {
  for (int i = 0; i < 100001; ++i)
    a[i] = __VERIFIER_nondet_int();
  int m = a[1];
  for (int i = 0; i < 100000; ++i)
    if (a[i + 1] > m)
      m = a[i + 1];
  unsigned x = __VERIFIER_nondet_uint();
  if (x < 100000 && a[x + 1] > m)
    reach_error();
}
