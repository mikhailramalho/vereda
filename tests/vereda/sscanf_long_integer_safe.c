// The value a number in a long symbolic input stores is exact: zeros in
// front of it, its sign, its field width, more digits than the type holds,
// and the spaces %% skips.
// RUN: -m32 --unwind 65
// RUN: -m64 --unwind 65
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
extern unsigned __VERIFIER_nondet_uint(void);
static const char in[6][64] = {
    "   0000000000000000000000000000000000000000001234 %7",
    "-00000000000000000000000000000000000000000056x",
    "99999999999999999999999999999999 \t%-8",
    "-9223372036854775809",
    "+-1",
    " \n",
};
static const long long first[6] = {1234, -56, 9223372036854775807LL,
                                   -9223372036854775807LL - 1, 5, 5};
// The same with %lli, which reads the zeros in front as octal.
static const long long third[6] = {668, -46, 9223372036854775807LL,
                                   -9223372036854775807LL - 1, 5, 5};
static const int second[6] = {7, 6, -8, 6, 6, 6}, result[6] = {2, 1, 2, 1, 0, -1};
int main(void) {
  unsigned k = __VERIFIER_nondet_uint();
  if (k >= 6)
    return 0;
  char b[64];
  for (int i = 0; i < 64; i++)
    b[i] = in[k][i];
  long long v = 5, z = 5;
  int u = 6;
  int r = sscanf(b, "%lld%%%2d", &v, &u);
  assert(r == result[k]);
  assert(v == first[k]);
  assert(u == second[k]);
  sscanf(b, "%lli", &z);
  assert(z == third[k]);
  return 0;
}
