// RUN: --property unreach-call -m32 --k-induction --max-k-step 3
// RUN: --property unreach-call -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// A noncapturing source argument can still expose a stored frame link.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct record { void *self; unsigned data[8]; };
struct record saved;
unsigned state = 2;
void copy(void **p, struct record *source) {
  *p = p;
  memcpy(&saved, source, sizeof saved);
}
void step(void) {
  struct record r = {0};
  copy(&r.self, &r);
  state = 2 + saved.data[0];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2) reach_error();
  }
}
