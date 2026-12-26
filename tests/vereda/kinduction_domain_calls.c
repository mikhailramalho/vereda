// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The same two helper bodies have distinct actual arguments at each call.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

__attribute__((noinline)) static unsigned get(unsigned *row, int j) {
  return row[j];
}

__attribute__((noinline)) static void put(unsigned *dst, unsigned *src, int j, unsigned bias) {
  dst[j] = get(src, j) + bias;
}

int main(void) {
  unsigned a[32][512], b[32][512], c[32][512], d[32][512];
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j) {
      a[i][j] = __VERIFIER_nondet_uint() & 15;
      b[i][j] = __VERIFIER_nondet_uint() & 31;
    }
  for (int i = 0; i < 32; ++i)
    for (int j = 0; j < 512; ++j) {
      put(c[i], a[i], j, 1);
      put(d[i], b[i], j, 2);
    }
  unsigned r = __VERIFIER_nondet_uint() % 32;
  unsigned s = __VERIFIER_nondet_uint() % 512;
  while (__VERIFIER_nondet_uint())
    if (c[r][s] != a[r][s] + 1 || d[r][s] != b[r][s] + 2 || d[r][s] > 33)
      reach_error();
}
