// After a field that does not match, nothing more is stored and the result
// counts the fields before it, whatever the rest of the input holds.
// RUN: --incremental-bmc --max-k-step 45
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char b[40];
  for (int i = 0; i < 39; i++)
    b[i] = __VERIFIER_nondet_char();
  b[39] = 0;
  int v = 5, u = 6;
  char w[2] = "x";
  int r = sscanf(b, "%d,%1[a-c]%d", &v, w, &u);
  assert(r >= -1 && r <= 3);
  assert(r >= 1 || v == 5);
  assert(r >= 2 ? w[0] >= 'a' && w[0] <= 'c' : w[0] == 'x');
  assert(r == 3 || u == 6);
  assert(b[0] != 'z' || r == 0);
  assert(b[0] || r == -1);
  return 0;
}
