// RUN: -m32 --property unreach-call --max-k-step 4 --witness -
// RUN: -m64 --property unreach-call --max-k-step 4 --multi-property --witness -
// RUN: -m64 --property unreach-call --max-k-step 4 --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reduced from s10132.c. Witness generation activates the visit proof.
// An odd second difference requires a widened falling product. The step
// proof can use the same binomial terms as the preceding visit.
extern void reach_error(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
  unsigned char n = __VERIFIER_nondet_uchar(), x = __VERIFIER_nondet_uchar();
  if (n >= 16 || x >= 4)
    return 0;
  unsigned long long i = n + x, j = 2 * n;
  for (unsigned z = 0; z < n * 20u + x; ++z) {
    if ((i & 15) == i + i && j == 9)
      reach_error();
    i += 3;
    j += i;
  }
}
