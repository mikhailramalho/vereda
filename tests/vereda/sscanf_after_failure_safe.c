// A conversion stores only if all before it matched, also in a long
// symbolic input: %d takes at least one of the n characters, so the
// string of the rest and its zero fit in n bytes, for every n.
// RUN: --incremental-bmc --max-k-step 45
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  char *w = malloc(n);
  if (!w)
    return 0;
  int v;
  sscanf(b, "%d%[^,]", &v, w);
  free(w);
  return 0;
}
