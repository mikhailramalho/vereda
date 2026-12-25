// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The same physical index names the source and destination. The row
// suffix remains unchanged even though it lies inside the overall span.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[32][1500], b[32][1500];
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 1500; ++j)
      a[i][j] = __VERIFIER_nondet_uint();
  b[17][1000] = 42;
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 700; ++j)
      b[i][j] = a[i][j];
  while (__VERIFIER_nondet_uint())
    if (b[17][33] != a[17][33] || b[17][1000] != 42)
      reach_error();
}
