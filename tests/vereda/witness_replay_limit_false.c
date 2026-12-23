// RUN: -m32 --incremental-bmc --property unreach-call --witness -
// RUN: -m64 --incremental-bmc --property unreach-call --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: no witness: cannot write a violation witness across an unreplayed
// The compact replay asks for a factorisation. Without a time limit it
// held up the verdict that the summarised walk had already found.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int q[1000];
  unsigned m = __VERIFIER_nondet_uint();
  if (m > 1000)
    return 0;
  for (unsigned i = 0; i < m; i++)
    q[i] = __VERIFIER_nondet_uint();
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000 || n < 1)
    return 0;
  unsigned c = 0;
  for (unsigned i = 0; i < n; i++)
    c += 2;
  unsigned long long x = __VERIFIER_nondet_uint();
  unsigned long long y = __VERIFIER_nondet_uint();
  unsigned long long z = __VERIFIER_nondet_uint();
  if (x < 2 || y < 2 || x > 16777216 || y > 16777216)
    return 0;
  if (x * y == 17592186044423ULL + (c - 2) * z && (m < 1 || q[0] != 77))
    reach_error();
  return 0;
}
