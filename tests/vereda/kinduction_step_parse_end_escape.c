// RUN: --property unreach-call -m32 --k-induction --max-k-step 3
// RUN: --property unreach-call -m64 --k-induction --max-k-step 3
// EXPECT: k-induction with allocation in the loop or its calls: parse: e
// EXPECT: ^VERIFICATION UNKNOWN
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
