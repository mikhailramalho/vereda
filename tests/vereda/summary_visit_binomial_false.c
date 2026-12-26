// RUN: -m32 --property unreach-call --max-k-step 1 --witness -
// RUN: -m64 --property unreach-call --max-k-step 1 --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value: "\\\\result == 4"
// EXPECT: value: "\\\\result == 0"
// EXPECT: type: "target"
// The unique failing visit is z == 20 with n == 4 and x == 0.
extern void reach_error(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
  unsigned char n = __VERIFIER_nondet_uchar(), x = __VERIFIER_nondet_uchar();
  if (n >= 16 || x >= 4)
    return 0;
  unsigned long long i = n + x, j = 2 * n;
  for (unsigned z = 0; z < n * 20u + x; ++z) {
    if (i == 64 && j == 718)
      reach_error();
    i += 3;
    j += i;
  }
}
