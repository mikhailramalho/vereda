// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The prefix updates cells in place. Replaying an earlier store or
// skipping the first symbolic store changes the checked values.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[2][300];
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 2; ++i)
    for (unsigned j = 0; j < 300; ++j)
      a[i][j] += 1 + i + j + (j < 17 ? 0 : x);
  if (a[1][0] != 2 || a[0][16] != 17 || a[1][17] != 19 + x ||
      a[0][18] != 19 + x || a[1][299] != 301 + x)
    reach_error();
}
