// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each completed child contributes three increments, followed by a
// correction of two in the parent. Exercise both orders of the comparison.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1023)
    return 0;
  unsigned u = 0;
  while (u <= n) {
    for (unsigned j = 0; j < 3; ++j)
      ++u;
    u -= 2;
  }
  if (u != n + 1)
    reach_error();

  u = 0;
  while (n > u) {
    for (unsigned j = 0; j < 3; ++j)
      ++u;
    u -= 2;
  }
  if (u != n)
    reach_error();

  int s = (int)(__VERIFIER_nondet_uint() & 1023) - 5, i = 0;
  while (s >= i) {
    for (int j = 0; j < 3; ++j)
      ++i;
    i -= 2;
  }
  if (i != (s < 0 ? 0 : s + 1))
    reach_error();

  i = 0;
  while (i < s) {
    for (int j = 0; j < 3; ++j)
      ++i;
    i -= 2;
  }
  if (i != (s < 0 ? 0 : s))
    reach_error();
}
