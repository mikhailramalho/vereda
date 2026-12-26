// RUN: -m32 --property unreach-call --k-induction --max-k-step 32
// RUN: -m64 --property unreach-call --k-induction --max-k-step 32
// EXPECT: ^VERIFICATION FAILED$
// A conflicting comparison cannot establish a false copy claim.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#define N 16
int main(void) {
  int a[N], b[N], c[N], same = 1;
  for (int i = 0; i < N; i++) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 0; i < N; i++) {
    if (a[i] != b[i])
      same = 0;
    c[i] = a[i];
    if (i == 0)
      c[i] ^= 1;
  }
  if (same)
    for (int i = 0; i < N; i++)
      if (a[i] != b[i])
        reach_error();
  for (int i = 0; i < N; i++)
    if (a[i] != c[i])
      reach_error();
  return 0;
}
