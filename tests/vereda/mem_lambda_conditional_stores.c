// RUN: -m32 --max-k-step 1 --property unreach-call
// RUN: -m64 --max-k-step 1 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised 2 array loop
// Both loops have independent outputs. At index 19999 the second loop
// either keeps both initial values or writes a correlated pair.

extern short __VERIFIER_nondet_short(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void reach_error(void);

int main(void) {
  int a[20000], b[20000];
  for (int i = 0; i < 20000; ++i) {
    a[i] = i;
    b[i] = i;
  }
  for (int i = 0; i < 20001; ++i)
    if (i < 20000 && __VERIFIER_nondet_short()) {
      int k = __VERIFIER_nondet_uchar();
      a[i] = k;
      b[i] = k * k;
    }
  if (a[19999] != b[19999] && b[19999] != a[19999] * a[19999])
    reach_error();
}
