// RUN: -m32 --property unreach-call --max-k-step 1 --witness -
// RUN: -m64 --property unreach-call --witness -
// EXPECT: value: "\\\\result == 7"
// EXPECT: type: "target"
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
#define R 50
#define C 257
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned a[R][C];
int main(void) {
  for (unsigned i = 0; i < R; i++)
    for (unsigned j = 0; j < C; j++)
      a[i][j] = i * 3 + j;
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  if (x < R && y < C && a[x][y] != x * 3 + y + (x == 7))
    reach_error();
}
