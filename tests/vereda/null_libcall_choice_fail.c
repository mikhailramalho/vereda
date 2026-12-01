// RUN: --multi-property --unwind 8
// EXPECT: FAILED +\[main\.null-pointer-dereference\.\d+\]  line 20
// EXPECT: FAILED +\[main\.null-pointer-dereference\.\d+\]  line 21
// EXPECT: FAILED +\[main\.null-pointer-dereference\.\d+\]  line 22
// EXPECT: FAILED +\[main\.null-pointer-dereference\.\d+\]  line 23
// EXPECT: FAILED +\[main\.null-pointer-dereference\.\d+\]  line 24
// EXPECT: ^VERIFICATION FAILED$
// A null choice passed to a modelled library function reaches the model's
// null check: InstCombine marked these arguments nonnull and dropped the
// null as undefined behaviour before the models were linked (#649).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
char buf[16];
int main(void) {
  const char *s = __VERIFIER_nondet_int() ? "hello" : 0;
  char *d;
  int r = 0;
  r += strcmp(s, "a");
  r += strncmp(s, "abc", 2);
  r += strcpy(buf, s) != 0;
  r += (d = strdup(s)) != 0;
  r += puts(s);
  free(d);
  return r;
}
