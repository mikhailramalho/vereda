// One byte less than sscanf_after_failure_safe.c: "1a" writes two bytes into
// an object of one.
// RUN: --incremental-bmc --max-k-step 45
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char b[40];
  for (int i = 0; i < 39; i++)
    b[i] = __VERIFIER_nondet_char();
  unsigned n = __VERIFIER_nondet_uint() % 40;
  b[n] = 0;
  if (!n)
    return 0;
  char *w = malloc(n - 1);
  if (!w)
    return 0;
  int v;
  sscanf(b, "%d%[^,]", &v, w);
  free(w);
  return 0;
}
