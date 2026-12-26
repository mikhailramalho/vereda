// RUN: -m32 --property unreach-call --witness -
// RUN: -m64 --property unreach-call --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: a\[0\]\[16\] = 17;
// EXPECT: a\[1\]\[17\] = 61;
// EXPECT: type: "target"
// EXPECT: value: "\\\\result == 42"
// The target needs the updated concrete prefix, first symbolic cell
// and the tail, all with the same input.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[2][300];
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 2; ++i)
    for (unsigned j = 0; j < 300; ++j)
      a[i][j] += 1 + i + j + (j < 17 ? 0 : x);
  if (a[1][0] == 2 && a[0][16] == 17 && a[1][17] == 61 &&
      a[0][18] == 61 && a[1][299] == 343)
    reach_error();
}
