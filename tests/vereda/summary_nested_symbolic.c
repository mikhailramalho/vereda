// RUN: -m32 --property unreach-call --max-k-step 1
// RUN: -m64 --property unreach-call --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define R 1000
#define C 4
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned a[R][C];
int main(void) {
  for (unsigned i = 0; i < R; i++)
    for (unsigned j = 0; j < C; j++)
      a[i][j] = i * 3 + j;
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  if (x < R && y < C && a[x][y] != x * 3 + y)
    reach_error();
}
