// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned state = 2;
char **saved;
void parse(const char *s) {
  char *e;
  saved = &e;
  unsigned long v = strtoul(s, &e, 10);
  state = v + (e != s + 1);
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    parse("2");
    if (state != 2) reach_error();
  }
}
