// RUN: -m32 --property unreach-call --max-k-step 1 -DR=1000 -DC=4
// RUN: -m64 --property unreach-call --max-k-step 1 -DR=1000 -DC=4
// RUN: -m64 --property unreach-call -DR=500 -DC=4
// RUN: -m64 --property unreach-call -DR=50 -DC=64
// RUN: -m64 --property unreach-call -DR=50 -DC=255
// RUN: -m64 --property unreach-call -DR=50 -DC=256
// RUN: -m64 --property unreach-call -DR=50 -DC=257
// RUN: -m64 --property unreach-call -DR=50 -DC=600
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The normal incremental settings exercise the extension path that used
// to leave a symbolic read behind thousands of concrete stores.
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
