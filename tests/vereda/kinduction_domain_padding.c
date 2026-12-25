// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One sentinel lies between columns, the other in the gap between rows.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned a[32][1040];
  a[17][1032] = 42;
  a[17][31] = 98;
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j)
      a[i][2 * j] = __VERIFIER_nondet_uint() & 15;
  int seen = 0;
  while (__VERIFIER_nondet_uint()) {
    if (seen && (a[17][1032] != 42 || a[17][31] != 98 || a[17][32] > 15))
      reach_error();
    seen = 1;
  }
}
